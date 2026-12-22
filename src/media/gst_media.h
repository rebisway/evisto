// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <chrono>
#include <cstdint>
#include <thread>
#include <mutex>
#include <string>

namespace media::gst
{
	inline bool available(std::string* error = nullptr)
	{
		static std::once_flag once;
		static bool ok = false;
		static std::string failure;
		std::call_once(once, [] {
			GError* err = nullptr;
			ok = gst_init_check(nullptr, nullptr, &err);
			if (err) { failure = err->message; g_error_free(err); }
		});
		if (!ok && error) *error = failure;
		return ok;
	}
	inline std::string message_error(GstMessage* msg)
	{
		GError* err = nullptr;
		gst_message_parse_error(msg, &err, nullptr);
		std::string text = err ? err->message : "Media error";
		if (err) g_error_free(err);
		return text;
	}
	// Presentations only supply local assets; block redirections to network sources.
	inline void local_source(GstElement*, GstElement* source, gpointer)
	{
		GstElementFactory* factory = gst_element_get_factory(source);
		if (!factory || std::string(GST_OBJECT_NAME(factory)) != "filesrc")
		{
			gst_element_set_locked_state(source, TRUE);
			GST_ELEMENT_ERROR(source, RESOURCE, OPEN_READ, ("Only local media files are supported"), (NULL));
		}
	}
	inline bool has_element(const char* name)
	{
		auto* factory = gst_element_factory_find(name);
		if (!factory) return false;
		gst_object_unref(factory);
		return true;
	}
	// Common writer for offline video export and the presenter recording. Filesink locations are explicit paths.
	class Writer
	{
	public:
		~Writer()
		{
			if (_pipe) gst_element_set_state(_pipe, GST_STATE_NULL);
			if (_video) gst_object_unref(_video);
			if (_audio) gst_object_unref(_audio);
			if (_pipe) gst_object_unref(_pipe);
		}
		static bool supported(bool video)
		{
			return available() && has_element("avenc_aac") && has_element("aacparse") && has_element("mp4mux")
				&& (!video || (has_element("x264enc") && has_element("h264parse")));
		}
		bool open(const std::string& path, int rate, int channels, int width = 0, int height = 0, int fps = 0)
		{
			if (!supported(width > 0)) { error = "GStreamer H.264/AAC encoding plugins are missing"; return false; }
			std::string pipeline = "appsrc name=audio format=time block=false ! queue ! audioconvert ! audioresample ! avenc_aac bitrate=128000 ! aacparse ! mux. ";
			if (width)
				pipeline += "appsrc name=video format=time block=false ! queue ! videoconvert ! video/x-raw,format=I420 ! x264enc tune=zerolatency speed-preset=veryfast bitrate=4000 ! h264parse ! mux. ";
			pipeline += "mp4mux name=mux ! filesink name=destination";
			GError* err = nullptr;
			_pipe = gst_parse_launch(pipeline.c_str(), &err);
			if (err) { error = err->message; g_error_free(err); return false; }
			if (!_pipe) { error = "Cannot create encoder pipeline"; return false; }
			GstElement* destination = gst_bin_get_by_name(GST_BIN(_pipe), "destination");
			if (!destination) { error = "Cannot create output file"; return false; }
			g_object_set(destination, "location", path.c_str(), nullptr);
			gst_object_unref(destination);
			_audio = gst_bin_get_by_name(GST_BIN(_pipe), "audio");
			_video = width ? gst_bin_get_by_name(GST_BIN(_pipe), "video") : nullptr;
			if (!_audio || (width && !_video)) { error = "Missing encoder source"; return false; }
			GstCaps* caps = gst_caps_new_simple("audio/x-raw", "format", G_TYPE_STRING, "F32LE", "layout", G_TYPE_STRING, "interleaved",
				"rate", G_TYPE_INT, rate, "channels", G_TYPE_INT, channels, nullptr);
			gst_app_src_set_caps(GST_APP_SRC(_audio), caps);
			gst_caps_unref(caps);
			if (_video)
			{
				caps = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "RGBA", "width", G_TYPE_INT, width,
					"height", G_TYPE_INT, height, "framerate", GST_TYPE_FRACTION, fps, 1, nullptr);
				gst_app_src_set_caps(GST_APP_SRC(_video), caps);
				gst_caps_unref(caps);
			}
			if (gst_element_set_state(_pipe, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE)
			{
				error = "Cannot start encoder"; return false;
			}
			return true;
		}
		bool push_audio(const float* data, size_t count, uint64_t frame, int rate, int channels)
		{
			return push(_audio, data, count * sizeof(float), frame, count / channels, rate);
		}
		bool push_video(const uint8_t* data, size_t count, uint64_t frame, int fps)
		{
			return push(_video, data, count, frame, 1, fps);
		}
		bool finish()
		{
			if (_video) gst_app_src_end_of_stream(GST_APP_SRC(_video));
			if (_audio) gst_app_src_end_of_stream(GST_APP_SRC(_audio));
			GstBus* bus = gst_element_get_bus(_pipe);
			GstMessage* msg = gst_bus_timed_pop_filtered(bus, 30 * GST_SECOND, (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));
			gst_object_unref(bus);
			if (!msg) { error = "Encoder did not finish"; return false; }
			if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) error = message_error(msg);
			gst_message_unref(msg);
			return error.empty();
		}
		std::string error;
	private:
		GstElement* _pipe = nullptr;
		GstElement* _audio = nullptr;
		GstElement* _video = nullptr;
		bool check()
		{
			GstBus* bus = gst_element_get_bus(_pipe);
			if (GstMessage* msg = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR))
			{
				error = message_error(msg);
				gst_message_unref(msg);
			}
			gst_object_unref(bus);
			return error.empty();
		}
		bool push(GstElement* source, const void* data, size_t bytes, uint64_t frame, uint64_t count, int rate)
		{
			if (!bytes) return check();
			// Limit the appsrc backlog while allowing both muxer inputs to progress.
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
			while (gst_app_src_get_current_level_bytes(GST_APP_SRC(source)) > 32ull * 1024 * 1024)
			{
				if (!check()) return false;
				if (std::chrono::steady_clock::now() >= deadline) { error = "Encoder stalled"; return false; }
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
			}
			if (!check()) return false;
			GstBuffer* buffer = gst_buffer_new_allocate(nullptr, bytes, nullptr);
			if (!buffer) { error = "Cannot allocate media buffer"; return false; }
			gst_buffer_fill(buffer, 0, data, bytes);
			GST_BUFFER_PTS(buffer) = gst_util_uint64_scale(frame, GST_SECOND, rate);
			GST_BUFFER_DURATION(buffer) = gst_util_uint64_scale(frame + count, GST_SECOND, rate) - GST_BUFFER_PTS(buffer);
			if (gst_app_src_push_buffer(GST_APP_SRC(source), buffer) != GST_FLOW_OK)
			{
				if (check()) error = "Cannot write media buffer";
				return false;
			}
			return true;
		}
	};

}

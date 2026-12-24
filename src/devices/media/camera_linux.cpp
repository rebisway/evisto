// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Cameras of Linux, by V4L2. The user must be allowed to read /dev/video*, through the session or the group "video".

#include "devices/media/camera_device.h"
#include "stb/stb_image.h"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace media
{
	// Huffman tables of the JPEG standard: many cameras leave them out of their pictures
	static const uint8_t huffman[] = {
		0xFF, 0xC4, 0x01, 0xA2, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02,
		0x04, 0x03, 0x05, 0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31,
		0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52,
		0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A,
		0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57,
		0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83,
		0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
		0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
		0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8,
		0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0x01, 0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01,
		0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
		0x0B, 0x11, 0x00, 0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00, 0x01,
		0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14,
		0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25,
		0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46,
		0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A,
		0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94,
		0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
		0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8,
		0xD9, 0xDA, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA,
	};

	static int request(int fd, unsigned long what, void* value)
	{
		int r;
		do
			r = ioctl(fd, what, value);
		while (r < 0 && errno == EINTR);
		return r;
	}

	// Opens a camera if it can give moving pictures; -1 otherwise, with errno
	static int open_device(int index, std::string& name)
	{
		const std::string path = "/dev/video" + std::to_string(index);
		const int fd = open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0)
			return -1;
		v4l2_capability c{};
		const bool ok = request(fd, VIDIOC_QUERYCAP, &c) == 0;
		const uint32_t can = c.capabilities & V4L2_CAP_DEVICE_CAPS ? c.device_caps : c.capabilities;
		if (!ok || !(can & V4L2_CAP_VIDEO_CAPTURE) || !(can & V4L2_CAP_STREAMING))
		{
			close(fd);
			errno = ENODEV;								// a camera also has nodes without pictures, for its settings
			return -1;
		}
		name = (const char*)c.card;
		return fd;
	}

	static constexpr int max_devices = 64;

	std::vector<std::string> device_names()
	{
		std::vector<std::string> out;
		std::string name;
		for (int i = 0; i < max_devices; i++)
			if (const int fd = open_device(i, name); fd >= 0)
			{
				out.push_back(name);
				close(fd);
			}
		return out;
	}

	struct Mode
	{
		uint32_t format = 0, width = 0, height = 0;
		v4l2_fract interval{ 1, 30 };					// seconds per picture
	};

	// The nearest to 1280 x 720 that moves smoothly, among the formats read below
	static Mode choose_mode(int fd)
	{
		Mode best;
		double least = 1e300;
		for (const uint32_t format : { V4L2_PIX_FMT_YUYV, V4L2_PIX_FMT_NV12, V4L2_PIX_FMT_MJPEG })
		{
			v4l2_frmsizeenum size{};
			size.pixel_format = format;
			for (; request(fd, VIDIOC_ENUM_FRAMESIZES, &size) == 0; size.index++)
			{
				Mode m;
				m.format = format;
				const bool steps = size.type != V4L2_FRMSIZE_TYPE_DISCRETE;		// any size between two bounds
				m.width = steps ? std::clamp<uint32_t>(1280, size.stepwise.min_width, size.stepwise.max_width) : size.discrete.width;
				m.height = steps ? std::clamp<uint32_t>(720, size.stepwise.min_height, size.stepwise.max_height) : size.discrete.height;
				double fps = 0.0;
				v4l2_frmivalenum interval{};
				interval.pixel_format = format, interval.width = m.width, interval.height = m.height;
				for (; request(fd, VIDIOC_ENUM_FRAMEINTERVALS, &interval) == 0; interval.index++)
				{
					const v4l2_fract f = interval.type == V4L2_FRMIVAL_TYPE_DISCRETE ? interval.discrete : interval.stepwise.min;
					if (f.numerator && (double)f.denominator / f.numerator > fps)
						fps = (double)f.denominator / f.numerator, m.interval = f;
					if (interval.type != V4L2_FRMIVAL_TYPE_DISCRETE)
						break;
				}
				// a driver that does not tell its rates is taken as smooth
				const double cost = std::fabs((double)m.width * m.height - 1280.0 * 720.0) / 1e4 + (fps > 0.0 && fps < 24.0 ? (24.0 - fps) * 50.0 : 0.0);
				if (m.width && m.height && cost < least)
					best = m, least = cost;
				if (steps)
					break;
			}
		}
		return best;
	}

	// BT.601, limited range: what cameras give
	static void put(uint8_t* out, int y, int u, int v)
	{
		auto byte = [](int c) { return (uint8_t)std::clamp(c >> 8, 0, 255); };
		const int l = 298 * (y - 16) + 128;
		u -= 128, v -= 128;
		out[0] = byte(l + 516 * u), out[1] = byte(l - 100 * u - 208 * v), out[2] = byte(l + 409 * v), out[3] = 255;
	}

	static bool convert(const v4l2_pix_format& f, const uint8_t* data, size_t size, std::vector<uint8_t>& out)
	{
		const int w = (int)f.width, h = (int)f.height;
		const size_t row = f.bytesperline;
		out.resize((size_t)w * h * 4);
		if (f.pixelformat == V4L2_PIX_FMT_YUYV)
		{
			if (row < (size_t)w * 2 || size < row * h)
				return false;
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
				{
					const uint8_t* pair = data + y * row + (x & ~1) * 2;
					put(&out[((size_t)y * w + x) * 4], pair[(x & 1) * 2], pair[1], pair[3]);
				}
			return true;
		}
		if (f.pixelformat == V4L2_PIX_FMT_NV12)
		{
			if (row < (size_t)w || size < row * h + row * (h / 2))
				return false;
			const uint8_t* colors = data + row * h;
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
				{
					const uint8_t* c = colors + std::min(y / 2, h / 2 - 1) * row + (x & ~1);
					put(&out[((size_t)y * w + x) * 4], data[y * row + x], c[0], c[1]);
				}
			return true;
		}
		// JPEG: the tables go just after the start marker when there is none before the picture itself
		if (size < 4 || data[0] != 0xFF || data[1] != 0xD8)
			return false;
		bool tables = false;
		for (size_t i = 2; i + 4 <= size && data[i] == 0xFF && data[i + 1] != 0xDA; i += 2 + (data[i + 2] << 8 | data[i + 3]))
			tables |= data[i + 1] == 0xC4;
		std::vector<uint8_t> whole;
		if (!tables)
		{
			whole.reserve(size + sizeof(huffman));
			whole.insert(whole.end(), data, data + 2);
			whole.insert(whole.end(), huffman, huffman + sizeof(huffman));
			whole.insert(whole.end(), data + 2, data + size);
			data = whole.data(), size = whole.size();
		}
		int pw = 0, ph = 0, n = 0;
		uint8_t* p = stbi_load_from_memory(data, (int)size, &pw, &ph, &n, 4);
		const bool ok = p && pw == w && ph == h;
		for (size_t i = 0; ok && i < out.size(); i += 4)
			out[i] = p[i + 2], out[i + 1] = p[i + 1], out[i + 2] = p[i], out[i + 3] = 255;
		stbi_image_free(p);
		return ok;
	}

	static const char* error_key(int error)
	{
		return error == EACCES || error == EPERM ? "CAMERA_DENIED" : error == EBUSY ? "CAMERA_BUSY" : error == ENODEV ? "CAMERA_NONE" : "CAMERA_FAILED";
	}

	void run_device(Camera::State& s)
	{
		std::string name;
		int fd = -1, why = ENODEV;
		for (int i = 0; i < max_devices && fd < 0; i++)
		{
			fd = open_device(i, name);
			if (fd < 0 && errno != ENOENT && errno != ENODEV)
				why = errno;
			else if (fd >= 0 && !s.name.empty() && name != s.name)
				close(fd), fd = -1;
		}
		if (fd < 0)
			return s.fail(error_key(why), std::strerror(why));

		struct Buffer { void* data; size_t size; };
		std::vector<Buffer> buffers;
		int error = 0;
		auto call = [&](unsigned long what, void* value) {
			if (!error && request(fd, what, value) < 0)
				error = errno;
			return !error;
		};
		const Mode mode = choose_mode(fd);
		v4l2_format format{};
		v4l2_pix_format& pix = format.fmt.pix;
		format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		pix.width = mode.width, pix.height = mode.height, pix.pixelformat = mode.format, pix.field = V4L2_FIELD_ANY;
		if (!mode.format)
			error = EINVAL;
		if (call(VIDIOC_S_FMT, &format) && pix.pixelformat != mode.format)
			error = EINVAL;
		v4l2_streamparm rate{};
		rate.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		rate.parm.capture.timeperframe = mode.interval;
		if (!error)
			request(fd, VIDIOC_S_PARM, &rate);			// a driver without this setting keeps its own rate

		v4l2_requestbuffers wanted{};
		wanted.count = 4, wanted.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, wanted.memory = V4L2_MEMORY_MMAP;
		call(VIDIOC_REQBUFS, &wanted);
		for (uint32_t i = 0; !error && i < wanted.count; i++)
		{
			v4l2_buffer b{};
			b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, b.memory = V4L2_MEMORY_MMAP, b.index = i;
			if (!call(VIDIOC_QUERYBUF, &b))
				break;
			void* p = mmap(nullptr, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, b.m.offset);
			if (p == MAP_FAILED)
				error = errno;
			else
				buffers.push_back({ p, b.length }), call(VIDIOC_QBUF, &b);
		}
		int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		if (call(VIDIOC_STREAMON, &type))
			Logger::log("Camera: " + name + ", " + std::to_string(pix.width) + " x " + std::to_string(pix.height));

		std::vector<uint8_t> picture;
		int silent = 0;									// waits in a row without a picture
		while (!error && !s.quit)
		{
			pollfd p{ fd, POLLIN, 0 };
			const int ready = poll(&p, 1, 200);
			if (ready < 0 && errno != EINTR)
				error = errno;
			else if (ready > 0 && (p.revents & (POLLERR | POLLHUP | POLLNVAL)))
				error = ENODEV;							// unplugged
			else if (ready == 0 && ++silent > 25)
				error = ETIMEDOUT;
			if (error || ready <= 0)
				continue;
			v4l2_buffer b{};
			b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, b.memory = V4L2_MEMORY_MMAP;
			if (request(fd, VIDIOC_DQBUF, &b) < 0)
			{
				if (errno != EAGAIN)
					error = errno;
				continue;
			}
			silent = 0;
			if (b.index < buffers.size() && !(b.flags & V4L2_BUF_FLAG_ERROR)
				&& convert(pix, (const uint8_t*)buffers[b.index].data, std::min<size_t>(b.bytesused, buffers[b.index].size), picture))
				s.give(picture.data(), (ptrdiff_t)pix.width * 4, (int)pix.width, (int)pix.height);
			call(VIDIOC_QBUF, &b);
		}
		if (error && !s.quit)
			s.fail(error_key(error), std::strerror(error));
		request(fd, VIDIOC_STREAMOFF, &type);
		for (const Buffer& b : buffers)
			munmap(b.data, b.size);
		close(fd);
	}
}

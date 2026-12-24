// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Cameras of macOS, by AVFoundation (compiled with ARC). The system asks the user for the permission the first time.

#include "devices/media/camera_device.h"
#include <chrono>
#include <memory>
#include <thread>
#import <AVFoundation/AVFoundation.h>

// Receives the pictures, on a queue of its own
@interface EvistoCameraReader : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
{
@public
	media::Camera::State* state;						// outlives the queue: see run_device
}
@end

@implementation EvistoCameraReader
- (void)captureOutput:(AVCaptureOutput*)output didOutputSampleBuffer:(CMSampleBufferRef)sample fromConnection:(AVCaptureConnection*)connection
{
	CVImageBufferRef image = CMSampleBufferGetImageBuffer(sample);
	if (!image || CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		return;
	if (const uint8_t* top = (const uint8_t*)CVPixelBufferGetBaseAddress(image))
		state->give(top, (ptrdiff_t)CVPixelBufferGetBytesPerRow(image), (int)CVPixelBufferGetWidth(image), (int)CVPixelBufferGetHeight(image));
	CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
}
@end

namespace media
{
	static NSArray<AVCaptureDevice*>* devices()
	{
		// deprecated, but the only call that finds every kind of camera on all the versions of macOS
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
		return [AVCaptureDevice devicesWithMediaType:AVMediaTypeVideo];
#pragma clang diagnostic pop
	}

	std::vector<std::string> device_names()
	{
		std::vector<std::string> out;
		@autoreleasepool
		{
			for (AVCaptureDevice* d in devices())
				out.push_back(d.localizedName.UTF8String);
		}
		return out;
	}

	static void wait_a_little()
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
	}

	// Waits for the answer of the user when the system asks for it
	static bool allowed(const Camera::State& s)
	{
		if (@available(macOS 10.14, *))
		{
			if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo] == AVAuthorizationStatusNotDetermined)
			{
				const auto answered = std::make_shared<std::atomic<bool>>(false);
				[AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL granted) { *answered = true; }];
				while (!*answered && !s.quit)
					wait_a_little();
			}
			return [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo] == AVAuthorizationStatusAuthorized;
		}
		return true;
	}

	void run_device(Camera::State& s)
	{
		@autoreleasepool
		{
			AVCaptureDevice* device = nil;
			for (AVCaptureDevice* d in devices())
				if (!device && (s.name.empty() || s.name == d.localizedName.UTF8String))
					device = d;
			if (!device)
				return s.fail("CAMERA_NONE", "not found");
			if (!allowed(s))
			{
				if (!s.quit)
					s.fail("CAMERA_DENIED", "access refused");
				return;
			}
			NSError* error = nil;
			AVCaptureSession* session = [[AVCaptureSession alloc] init];
			AVCaptureDeviceInput* input = [AVCaptureDeviceInput deviceInputWithDevice:device error:&error];
			AVCaptureVideoDataOutput* output = [[AVCaptureVideoDataOutput alloc] init];
			if (!input || ![session canAddInput:input] || ![session canAddOutput:output])
				return s.fail("CAMERA_FAILED", error ? error.localizedDescription.UTF8String : "cannot be opened");
			[session addInput:input];
			if ([session canSetSessionPreset:AVCaptureSessionPreset1280x720])
				session.sessionPreset = AVCaptureSessionPreset1280x720;
			output.videoSettings = @{ (NSString*)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA) };
			output.alwaysDiscardsLateVideoFrames = YES;
			EvistoCameraReader* reader = [[EvistoCameraReader alloc] init];
			reader->state = &s;
			dispatch_queue_t queue = dispatch_queue_create("evisto.camera", DISPATCH_QUEUE_SERIAL);
			[output setSampleBufferDelegate:reader queue:queue];
			[session addOutput:output];
			[session startRunning];
			if (!session.running)
				s.fail("CAMERA_FAILED", "does not start");
			else
				Logger::log("Camera: " + std::string(device.localizedName.UTF8String));
			while (session.running && !s.quit)
			{
				if (!device.connected)
				{
					s.fail("CAMERA_NONE", "unplugged");
					break;
				}
				wait_a_little();
			}
			[session stopRunning];
			[output setSampleBufferDelegate:nil queue:nil];
			dispatch_sync(queue, ^{});						// the last picture is delivered before the state goes away
		}
	}
}

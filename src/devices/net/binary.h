// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Binary frames of a fixed length: a header, fields, and a checksum at the end
// - a field is named offset:type from the start of the frame (2:u16, 4:i16be, 6:f32); types u8 i8 u16 i16 u32 i32 f32,
//   little endian unless followed by be
// - a sent message is made of bytes in hexadecimal and of {type} for the value: AA 55 01 {i16}

#pragma once
#ifndef _BINARY_H
#define _BINARY_H

#include <string>
#include <vector>

namespace net::binary
{
	enum class Check { None, Sum8, Xor8, Crc16 };			// Crc16: as Modbus, low byte first

	// "AA 55" as bytes; false when it is not hexadecimal
	bool parse_hex(const std::string& text, std::string& out);
	std::string to_hex(const std::string& bytes);
	// The checksum of the bytes, as it follows them
	std::string checksum(const std::string& bytes, Check check);
	// The complete frames at the start of `buffer`, which keeps what may begin the next one. A frame whose checksum is
	// wrong is left out, and the search starts again at its second byte
	std::vector<std::string> take_frames(std::string& buffer, const std::string& header, int length, Check check);
	// The value of a field of a frame; false for a bad name or a field past the end
	bool field(const std::string& frame, const std::string& name, double& out);
	// A message with its checksum; false for a bad template
	bool message(const std::string& form, double value, Check check, std::string& out);
}

#endif

// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A small XML reader for the documents of office suites: elements with their attributes and their text, in order. No
// validation, no namespaces (a name keeps its prefix, "p:sp"), entities decoded, DOCTYPE ignored.

#pragma once
#ifndef _XML_H
#define _XML_H

#include <string>
#include <utility>
#include <vector>

namespace xml
{
	struct Node
	{
		std::string name;							// "#text" for a piece of text, whose content is in `text`
		std::string text;
		std::vector<std::pair<std::string, std::string>> attributes;
		std::vector<Node> children;

		// Value of an attribute; `fallback` when it is missing
		std::string attr(const std::string& key, const std::string& fallback = "") const;
		bool has(const std::string& key) const;
		// First child element of that name; null when none
		const Node* child(const std::string& tag) const;
		// Walks down through the first child of each name
		const Node* path(const std::vector<std::string>& tags) const;
		// Child elements of that name, in order
		std::vector<const Node*> all(const std::string& tag) const;
		// First descendant element of that name, depth first
		const Node* find(const std::string& tag) const;
		// All the text below, concatenated
		std::string content() const;
	};

	// Parses a document; the root is a node without name holding the top element
	bool parse(const std::string& text, Node& root, std::string& error);
}

#endif

// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "import/xml.h"
#include <cstdlib>

namespace xml
{
	std::string Node::attr(const std::string& key, const std::string& fallback) const
	{
		for (const auto& a : attributes)
			if (a.first == key)
				return a.second;
		return fallback;
	}

	bool Node::has(const std::string& key) const
	{
		for (const auto& a : attributes)
			if (a.first == key)
				return true;
		return false;
	}

	const Node* Node::child(const std::string& tag) const
	{
		for (const Node& c : children)
			if (c.name == tag)
				return &c;
		return nullptr;
	}

	const Node* Node::path(const std::vector<std::string>& tags) const
	{
		const Node* n = this;
		for (const std::string& t : tags)
			if (!(n = n->child(t)))
				return nullptr;
		return n;
	}

	std::vector<const Node*> Node::all(const std::string& tag) const
	{
		std::vector<const Node*> out;
		for (const Node& c : children)
			if (c.name == tag)
				out.push_back(&c);
		return out;
	}

	const Node* Node::find(const std::string& tag) const
	{
		for (const Node& c : children)
		{
			if (c.name == tag)
				return &c;
			if (const Node* n = c.find(tag))
				return n;
		}
		return nullptr;
	}

	std::string Node::content() const
	{
		std::string out = text;
		for (const Node& c : children)
			out += c.content();
		return out;
	}

	namespace
	{
		void put_utf8(std::string& out, unsigned long cp)
		{
			if (cp < 0x80)
				out += (char)cp;
			else if (cp < 0x800)
				out += (char)(0xC0 | cp >> 6), out += (char)(0x80 | (cp & 0x3F));
			else if (cp < 0x10000)
				out += (char)(0xE0 | cp >> 12), out += (char)(0x80 | (cp >> 6 & 0x3F)), out += (char)(0x80 | (cp & 0x3F));
			else
				out += (char)(0xF0 | cp >> 18), out += (char)(0x80 | (cp >> 12 & 0x3F)), out += (char)(0x80 | (cp >> 6 & 0x3F)), out += (char)(0x80 | (cp & 0x3F));
		}

		std::string decode(const std::string& s)
		{
			if (s.find('&') == std::string::npos)
				return s;
			std::string out;
			for (size_t i = 0; i < s.size(); i++)
			{
				if (s[i] != '&')
				{
					out += s[i];
					continue;
				}
				// looked for in the next characters only: a text of "&" alone would be read to its end each time
				size_t end = i + 1;
				while (end < s.size() && end - i <= 10 && s[end] != ';')
					end++;
				if (end >= s.size() || end - i > 10)
				{
					out += s[i];
					continue;
				}
				const std::string name = s.substr(i + 1, end - i - 1);
				if (name == "lt") out += '<';
				else if (name == "gt") out += '>';
				else if (name == "amp") out += '&';
				else if (name == "quot") out += '"';
				else if (name == "apos") out += '\'';
				else if (name.size() > 1 && name[0] == '#')
					put_utf8(out, name[1] == 'x' ? std::strtoul(name.c_str() + 2, nullptr, 16) : std::strtoul(name.c_str() + 1, nullptr, 10));
				else
				{
					out += s[i];
					continue;
				}
				i = end;
			}
			return out;
		}

		struct Reader
		{
			const std::string& s;
			size_t i = 0;
			std::string error;

			bool starts(const char* t) const { return s.compare(i, std::char_traits<char>::length(t), t) == 0; }
			void blanks() { while (i < s.size() && (unsigned char)s[i] <= ' ') i++; }
			static bool name_char(char c) { return !((unsigned char)c <= ' ' || c == '=' || c == '>' || c == '/' || c == '<'); }

			// After "<": reads an element up to its end tag
			bool element(Node& node, int depth)
			{
				if (depth > 200)
					return error = "document nested too deeply", false;
				size_t b = i;
				while (i < s.size() && name_char(s[i]))
					i++;
				node.name = s.substr(b, i - b);
				for (;;)
				{
					blanks();
					if (i >= s.size())
						return error = "unexpected end", false;
					if (s[i] == '/')
					{
						i += 2;								// "/>"
						return true;
					}
					if (s[i] == '>')
					{
						i++;
						break;
					}
					b = i;
					while (i < s.size() && name_char(s[i]))
						i++;
					const std::string key = s.substr(b, i - b);
					blanks();
					if (i >= s.size() || s[i] != '=')
						return error = "attribute without value", false;
					i++;
					blanks();
					const char quote = i < s.size() ? s[i] : 0;
					if (quote != '"' && quote != '\'')
						return error = "attribute not quoted", false;
					const size_t close = s.find(quote, ++i);
					if (close == std::string::npos)
						return error = "attribute not closed", false;
					node.attributes.emplace_back(key, decode(s.substr(i, close - i)));
					i = close + 1;
				}
				return content(node, depth);
			}

			bool content(Node& node, int depth)
			{
				while (i < s.size())
				{
					if (s[i] != '<')
					{
						const size_t next = s.find('<', i);
						const std::string raw = s.substr(i, next == std::string::npos ? std::string::npos : next - i);
						Node t;
						t.name = "#text", t.text = decode(raw);
						node.children.push_back(std::move(t));
						i = next == std::string::npos ? s.size() : next;
					}
					else if (starts("<!--"))
					{
						const size_t e = s.find("-->", i);
						i = e == std::string::npos ? s.size() : e + 3;
					}
					else if (starts("<![CDATA["))
					{
						const size_t e = s.find("]]>", i);
						Node t;
						t.name = "#text", t.text = s.substr(i + 9, (e == std::string::npos ? s.size() : e) - i - 9);
						node.children.push_back(std::move(t));
						i = e == std::string::npos ? s.size() : e + 3;
					}
					else if (starts("<?"))
					{
						const size_t e = s.find("?>", i);
						i = e == std::string::npos ? s.size() : e + 2;
					}
					else if (starts("</"))
					{
						const size_t e = s.find('>', i);
						i = e == std::string::npos ? s.size() : e + 1;
						return true;
					}
					else
					{
						i++;
						Node c;
						if (!element(c, depth + 1))
							return false;
						node.children.push_back(std::move(c));
					}
				}
				return true;
			}
		};
	}

	bool parse(const std::string& text, Node& root, std::string& error)
	{
		root = Node();
		Reader r{ text };
		if (text.compare(0, 3, "\xEF\xBB\xBF") == 0)
			r.i = 3;
		// the prolog: declaration, comments, DOCTYPE (with its internal subset)
		for (;;)
		{
			r.blanks();
			if (r.starts("<?"))
				r.i = text.find("?>", r.i) == std::string::npos ? text.size() : text.find("?>", r.i) + 2;
			else if (r.starts("<!--"))
				r.i = text.find("-->", r.i) == std::string::npos ? text.size() : text.find("-->", r.i) + 3;
			else if (r.starts("<!"))
			{
				int depth = 0;
				while (r.i < text.size())
				{
					const char c = text[r.i++];
					depth += c == '[' ? 1 : c == ']' ? -1 : 0;
					if (c == '>' && depth <= 0)
						break;
				}
			}
			else
				break;
		}
		if (r.i >= text.size() || text[r.i] != '<')
			return error = "not an XML document", false;
		if (!r.content(root, 0))
			return error = r.error, false;
		// whitespace between elements is not content
		for (size_t k = root.children.size(); k-- > 0;)
			if (root.children[k].name == "#text")
				root.children.erase(root.children.begin() + k);
		return true;
	}
}

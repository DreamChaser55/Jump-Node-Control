#pragma once

#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

namespace fs = std::filesystem;

// Shortcuts, debuggers and terminals can all supply a different working directory.
inline const fs::path& runtime_root()
{
	static const fs::path directory = [] {
		std::wstring path(MAX_PATH, L'\0');
		for (;;)
		{
			const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
			if (length == 0) throw std::system_error(GetLastError(), std::system_category(), "GetModuleFileNameW");
			if (length < path.size())
			{
				path.resize(length);
				return fs::path(path).parent_path();
			}
			path.resize(path.size() * 2);
		}
	}();
	return directory;
}

inline std::string path_text(const fs::path& path)
{
	const auto utf8 = path.u8string();
	return {reinterpret_cast<const char*>(utf8.data()), utf8.size()};
}

inline rapidjson::Document read_json(const fs::path& path)
{
	std::ifstream input(path, std::ios::binary);
	if (!input) throw std::runtime_error("Cannot open " + path_text(path));
	std::string text{std::istreambuf_iterator<char>(input), {}};
	if (input.bad()) throw std::runtime_error("Cannot read " + path_text(path));

	rapidjson::Document document;
	document.Parse<rapidjson::kParseValidateEncodingFlag>(text.data(), text.size());
	if (document.HasParseError())
		throw std::runtime_error(std::format("{} at byte {}: {}", path_text(path),
			document.GetErrorOffset(), rapidjson::GetParseError_En(document.GetParseError())));
	if (const auto offset = text.find('\0'); offset != std::string::npos)
		throw std::runtime_error(std::format("{} at byte {}: unexpected null byte", path_text(path), offset));
	if (!document.IsObject()) throw std::runtime_error("Expected a JSON object in " + path_text(path));
	return document;
}

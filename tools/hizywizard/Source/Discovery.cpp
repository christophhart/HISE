// Included by Main.cpp inside hise::hizywizard.
struct Project
{
	File root, output;
	String nameSpace;
	StringArray types;
	Array<File> files;
	bool strict = false;

	Result load(const File& config)
	{
		StringArray lines;
		if (!config.existsAsFile())
			return Result::fail("Missing config: " + config.getFullPathName());
		config.readLines(lines);
		std::map<String, StringArray> settings;
		const StringArray keys { "PROJECT_NAME", "ROOT_DIR", "INPUT", "FILE_PATTERNS", "RECURSIVE", "EXCLUDE",
		                         "DOCUMENT_TYPES", "OUTPUT_FILE", "NAMESPACE", "WARN_AS_ERROR" };
		String pending;
		for (auto line : lines)
		{
			bool quoted = false;
			for (int i = 0; i < line.length(); ++i)
			{
				if (line[i] == '"') quoted = !quoted;
				if (!quoted && line[i] == '#')
				{
					line = line.substring(0, i);
					break;
				}
			}
			if (quoted) return Result::fail("Unclosed quote: " + line);
			line = line.trim();
			if (line.isEmpty()) continue;
			pending += line;
			if (pending.endsWithChar('\\'))
			{
				pending = pending.dropLastCharacters(1) + " ";
				continue;
			}
			auto key = pending.upToFirstOccurrenceOf("=", false, false).trim();
			const bool append = key.endsWithChar('+');
			if (append) key = key.dropLastCharacters(1).trimEnd();
			if (!keys.contains(key) || !pending.containsChar('='))
				return Result::fail("Invalid setting: " + pending);
			auto& values = settings[key];
			if (!append) values.clear();
			for (auto token : StringArray::fromTokens(pending.fromFirstOccurrenceOf("=", false, false), true))
				if (token.unquoted().isNotEmpty()) values.add(token.unquoted());
			pending.clear();
		}
		if (pending.isNotEmpty()) return Result::fail("Incomplete setting: " + pending);
		for (auto key : { "ROOT_DIR", "OUTPUT_FILE", "NAMESPACE", "RECURSIVE", "WARN_AS_ERROR" })
			if (settings.count(key) && settings[key].size() != 1)
				return Result::fail(String(key) + " needs one value");
		for (auto key : { "RECURSIVE", "WARN_AS_ERROR" })
			if (settings.count(key) && settings[key][0] != "YES" && settings[key][0] != "NO")
				return Result::fail(String(key) + " must be YES or NO");

		root = config.getParentDirectory().getChildFile(settings["ROOT_DIR"][0]);
		if (!root.isDirectory()) return Result::fail("Invalid root: " + root.getFullPathName());
		if (!settings["OUTPUT_FILE"].isEmpty()) output = root.getChildFile(settings["OUTPUT_FILE"][0]);
		nameSpace = settings["NAMESPACE"][0];
		strict = settings["WARN_AS_ERROR"][0] == "YES";
		types = settings["DOCUMENT_TYPES"];
		const StringArray known { "node", "class", "namespace", "field", "method" };
		if (types.isEmpty()) types = known;
		for (auto type : types)
			if (!known.contains(type)) return Result::fail("Unknown document type: " + type);

		auto patterns = settings["FILE_PATTERNS"];
		if (patterns.isEmpty()) patterns = StringArray { "*.h", "*.hpp", "*.cpp" };
		for (auto input : settings["INPUT"])
		{
			auto path = root.getChildFile(input);
			Array<File> matches;
			if (path.existsAsFile()) matches.add(path);
			else
			{
				const bool wildcard = path.getFileName().containsAnyOf("*?");
				auto dir = wildcard ? path.getParentDirectory() : path;
				if (!dir.isDirectory()) return Result::fail("Missing input: " + input);
				dir.findChildFiles(matches, File::findFiles, settings["RECURSIVE"][0] == "YES",
				                   wildcard ? path.getFileName() : patterns.joinIntoString(";"));
			}
			for (auto file : matches)
			{
				bool excluded = false;
				for (auto item : settings["EXCLUDE"])
				{
					auto skip = root.getChildFile(item);
					if (file == skip || file.isAChildOf(skip)
					    || file.getFullPathName().matchesWildcard(skip.getFullPathName(), false))
						excluded = true;
				}
				if (!excluded) files.addIfNotAlreadyThere(file);
			}
		}
		files.sort();
		return files.isEmpty() ? Result::fail("No input files") : Result::ok();
	}
};

struct Discovery
{
	struct Record { String location; var documentation; };
	std::map<std::pair<String, String>, Record> records;
	const Project& project;

	Result comment(const File& file, int line, String block)
	{
		auto lines = StringArray::fromLines(block.substring(3, block.length() - 2));
		for (int i = 0; i < lines.size(); ++i)
		{
			auto marker = lines[i].trim();
			if (marker.startsWithChar('*')) marker = marker.substring(1).trimStart();
			if (marker.isEmpty()) continue;
			auto tag = marker.initialSectionNotContaining(" \t");
			auto kind = tag.substring(1);
			if (!tag.startsWithChar('@') || !project.types.contains(kind)) return Result::ok();
			auto id = marker.substring(tag.length()).trim();
			auto location = file.getRelativePathFrom(project.root) + ":" + String(line + i);
			if (id.isEmpty()) return Result::fail(location + ": missing identity for " + tag);
			auto& record = records[{ kind, id }];
			if (record.location.isNotEmpty())
				return Result::fail(location + ": duplicate " + tag + " " + id + " (first at " + record.location + ")");

			// Blank only the marker, retaining the comment delimiters and original line offsets.
			auto blank = String::repeatedString(" ", marker.length());
			auto report = JavadocParser::parse(block.replaceFirstOccurrenceOf(marker, blank));
			for (const auto& finding : report.findings)
			{
				auto pos = finding.span.start;
				auto message = file.getRelativePathFrom(project.root) + ":" + String(line + pos.line - 1)
				             + ":" + String(pos.col) + ": " + finding.warning.errorMessage;
				if (project.strict) return Result::fail(message);
				std::cerr << message << std::endl;
			}
			record = { location, report.data };
			break;
		}
		return Result::ok();
	}

	Result scan(const File& file)
	{
		MemoryBlock bytes;
		if (!file.loadFileAsData(bytes)) return Result::fail("Cannot read " + file.getFullPathName());
		// Byte offsets are local to the lexer. Decode only complete UTF-8 comments.
		const std::string s(bytes.begin(), bytes.end());
		int line = 1;
		for (size_t p = 0; p < s.size();)
		{
			auto start = p;
			if (s.compare(p, 2, "//") == 0)
			{
				do
				{
					p = s.find('\n', p);
					if (p == s.npos) return Result::ok();
					++p;
				} while (s[p - 2] == '\\' || (s[p - 2] == '\r' && s[p - 3] == '\\'));
			}
			else if (s.compare(p, 2, "/*") == 0)
			{
				auto end = s.find("*/", p + 2);
				if (end == s.npos) return Result::fail(file.getFileName() + ":" + String(line) + ": unclosed comment");
				p = end + 2;
				if (s[start + 2] == '*' && p - start > 4)
					if (auto r = comment(file, line, String::fromUTF8(s.data() + start, (int)(p - start))); r.failed())
						return r;
			}
			else if (s.compare(p, 2, "R\"") == 0)
			{
				auto open = s.find_first_of("( \t\r\n", p + 2);
				if (open == s.npos || open - p > 18 || s[open] != '(') { ++p; continue; }
				auto delimiter = ")" + s.substr(p + 2, open - p - 2) + "\"";
				auto end = s.find(delimiter, open + 1);
				if (end == s.npos) return Result::fail(file.getFileName() + ": unclosed raw string");
				p = end + delimiter.size();
			}
			else if (s[p] == '"' || (s[p] == '\'' && !(p && std::isdigit((unsigned char)s[p - 1]))))
			{
				auto quote = s[p++];
				while (p < s.size() && s[p] != '\n')
				{
					auto c = s[p++];
					if (c == quote) break;
					if (c == '\\' && p < s.size())
						p += s.compare(p, 2, "\r\n") == 0 ? 2 : 1;
				}
			}
			else { if (s[p++] == '\n') ++line; continue; }
			line += (int)std::count(s.begin() + start, s.begin() + p, '\n');
		}
		return Result::ok();
	}
};

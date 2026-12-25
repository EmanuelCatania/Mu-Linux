// Ver DataUpgrade.h: qué hace y con qué reglas.

#include "DataUpgrade.h"

#include "Utf8Path.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	const char* const kStateDir = ".mu-data";

	const char* const kManifestHead = "# mu-data manifest 1";

	enum eKind
	{
		KIND_NONE = 0,	// binario o formato sin filas: se trata entero
		KIND_SCRIPT,	// .txt del server
		KIND_TOML,
		KIND_INI,		// .dat / .ini
	};

	struct Row
	{
		std::string Key;
		std::string Section;
		size_t First = 0;	// primera línea, con los comentarios pegados arriba
		size_t Last = 0;	// última línea
		uint64_t Hash = 0;
	};

	struct Section
	{
		size_t First = 0;	// primera línea del bloque (con los comentarios de arriba)
		size_t Last = 0;	// última línea del bloque
		size_t Insert = 0;	// línea antes de la cual va una fila nueva al final
	};

	struct Doc
	{
		eKind Kind = KIND_NONE;
		std::vector<std::string> Lines;
		std::string Eol = "\n";
		bool FinalEol = true;
		bool Keyed = false;	// admite mezcla por fila
		std::vector<Row> Rows;
		std::map<std::string, size_t> Index;
		std::map<std::string, Section> Sections;
	};

	struct Base
	{
		bool Any = false;
		std::map<std::string, uint64_t> Files;
		std::map<std::string, std::map<std::string, uint64_t>> Rows;
	};

	// Un cambio sobre las líneas originales del archivo del admin.
	struct Edit
	{
		size_t At = 0;		// índice de línea original
		size_t Remove = 0;	// líneas que se quitan desde At (0 = insertar antes de At)
		std::vector<std::string> Text;
		bool Block = false;	// pide una línea en blanco antes si la de arriba no lo es
		size_t Order = 0;
	};

	uint64_t Fnv(const std::string& s)
	{
		uint64_t h = 1469598103934665603ULL;

		for (unsigned char c : s)
		{
			h ^= c;

			h *= 1099511628211ULL;
		}

		return h;
	}

	std::string Hex(uint64_t v)
	{
		char buffer[20];

		std::snprintf(buffer, sizeof(buffer), "%016llx", (unsigned long long)v);

		return buffer;
	}

	bool ParseHex(const std::string& s, uint64_t& v)
	{
		if (s.size() != 16)
		{
			return false;
		}

		v = 0;

		for (char c : s)
		{
			int d = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;

			if (d < 0)
			{
				return false;
			}

			v = (v << 4) | (uint64_t)d;
		}

		return true;
	}

	std::string Trim(const std::string& s)
	{
		size_t a = s.find_first_not_of(" \t\r");

		if (a == std::string::npos)
		{
			return "";
		}

		size_t b = s.find_last_not_of(" \t\r");

		return s.substr(a, b - a + 1);
	}

	// Junta espacios y tabs seguidos en uno, fuera de comillas.
	std::string Normalize(const std::string& s)
	{
		std::string out;

		bool quoted = false;

		bool space = false;

		for (char c : Trim(s))
		{
			if (c == '"')
			{
				quoted = !quoted;
			}

			if (!quoted && (c == ' ' || c == '\t'))
			{
				space = true;

				continue;
			}

			if (space)
			{
				out += ' ';

				space = false;
			}

			out += c;
		}

		return out;
	}

	bool ReadFile(const fs::path& path, std::string& bytes)
	{
		std::ifstream file(path, std::ios::binary);

		if (!file)
		{
			return false;
		}

		std::ostringstream buffer;

		buffer << file.rdbuf();

		bytes = buffer.str();

		return true;
	}

	bool WriteFile(const fs::path& path, const std::string& bytes, std::string& error)
	{
		std::error_code ec;

		fs::create_directories(path.parent_path(), ec);

		std::ofstream file(path, std::ios::binary | std::ios::trunc);

		if (!file || !(file << bytes) || !file.flush())
		{
			error = "no se pudo escribir " + PathToUtf8(path);

			return false;
		}

		return true;
	}

	eKind KindOf(const std::string& rel)
	{
		size_t dot = rel.find_last_of('.');

		std::string ext = (dot == std::string::npos) ? "" : rel.substr(dot + 1);

		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });

		if (ext == "txt")
		{
			return KIND_SCRIPT;
		}

		if (ext == "toml")
		{
			return KIND_TOML;
		}

		if (ext == "dat" || ext == "ini")
		{
			return KIND_INI;
		}

		return KIND_NONE;
	}

	// Hash del archivo entero.  En los de texto el fin de línea no cuenta: un
	// editor que pasa de LF a CRLF no es una edición.
	uint64_t FileHash(eKind kind, const std::string& bytes)
	{
		if (kind == KIND_NONE)
		{
			return Fnv(bytes);
		}

		std::string text;

		text.reserve(bytes.size());

		for (char c : bytes)
		{
			if (c != '\r')
			{
				text += c;
			}
		}

		return Fnv(text);
	}

	void SplitLines(const std::string& bytes, Doc& doc)
	{
		doc.Eol = (bytes.find("\r\n") != std::string::npos) ? "\r\n" : "\n";

		doc.FinalEol = true;

		size_t pos = 0;

		while (pos < bytes.size())
		{
			size_t nl = bytes.find('\n', pos);

			std::string line = bytes.substr(pos, (nl == std::string::npos) ? std::string::npos : nl - pos);

			if (!line.empty() && line.back() == '\r')
			{
				line.pop_back();
			}

			doc.Lines.push_back(line);

			if (nl == std::string::npos)
			{
				doc.FinalEol = false;

				break;
			}

			pos = nl + 1;
		}
	}

	std::string JoinLines(const std::vector<std::string>& lines, const std::string& eol, bool finalEol)
	{
		std::string out;

		for (size_t n = 0; n < lines.size(); n++)
		{
			out += lines[n];

			if (n + 1 < lines.size() || finalEol)
			{
				out += eol;
			}
		}

		return out;
	}

	bool IsComment(eKind kind, const std::string& trimmed)
	{
		if (trimmed.empty())
		{
			return false;
		}

		switch (kind)
		{
			case KIND_SCRIPT:
			{
				return trimmed.compare(0, 2, "//") == 0;
			}

			case KIND_TOML:
			{
				return trimmed[0] == '#';
			}

			case KIND_INI:
			{
				return trimmed[0] == ';' || trimmed[0] == '#' || trimmed.compare(0, 2, "//") == 0;
			}

			default:
			{
				return false;
			}
		}
	}

	// Sube desde `line` mientras la línea de arriba sea un comentario (sin
	// líneas en blanco de por medio): esos comentarios acompañan a la fila.
	size_t AttachedStart(const Doc& doc, size_t line, size_t floor)
	{
		while (line > floor && IsComment(doc.Kind, Trim(doc.Lines[line - 1])))
		{
			line--;
		}

		return line;
	}

	// Columnas de una línea de script: separadas por espacios, con las comillas
	// agrupando.  Corta en "//" fuera de comillas.
	std::vector<std::string> ScriptTokens(const std::string& line)
	{
		std::vector<std::string> tokens;

		std::string current;

		bool quoted = false;

		bool any = false;

		for (size_t n = 0; n < line.size(); n++)
		{
			char c = line[n];

			if (!quoted && c == '/' && n + 1 < line.size() && line[n + 1] == '/')
			{
				break;
			}

			if (c == '"')
			{
				quoted = !quoted;

				current += c;

				any = true;

				continue;
			}

			if (!quoted && (c == ' ' || c == '\t' || c == '\r'))
			{
				if (any)
				{
					tokens.push_back(current);

					current.clear();

					any = false;
				}

				continue;
			}

			current += c;

			any = true;
		}

		if (any)
		{
			tokens.push_back(current);
		}

		return tokens;
	}

	bool IsInteger(const std::string& s)
	{
		if (s.empty())
		{
			return false;
		}

		for (char c : s)
		{
			if (c < '0' || c > '9')
			{
				return false;
			}
		}

		return true;
	}

	void AddRow(Doc& doc, const Row& row)
	{
		if (doc.Index.count(row.Key) != 0)
		{
			doc.Keyed = false;
		}

		doc.Index[row.Key] = doc.Rows.size();

		doc.Rows.push_back(row);
	}

	void ParseScript(Doc& doc)
	{
		doc.Keyed = true;

		bool inSection = false;

		std::string section;

		size_t floor = 0;

		bool closedRoot = false;

		for (size_t i = 0; i < doc.Lines.size(); i++)
		{
			std::vector<std::string> tokens = ScriptTokens(doc.Lines[i]);

			if (tokens.empty())
			{
				continue;
			}

			if (tokens.size() == 1 && tokens[0] == "end")
			{
				if (inSection)
				{
					Section& s = doc.Sections[section];

					s.Last = i;

					s.Insert = i;

					inSection = false;
				}
				else if (!closedRoot)
				{
					// Lista sin secciones: las filas nuevas van antes de este `end`.
					Section& s = doc.Sections[""];

					s.Last = i;

					s.Insert = i;

					closedRoot = true;
				}

				floor = i + 1;

				continue;
			}

			if (!inSection && tokens.size() == 1 && IsInteger(tokens[0]))
			{
				section = tokens[0];

				if (doc.Sections.count(section) != 0)
				{
					doc.Keyed = false;
				}

				Section s;

				s.First = AttachedStart(doc, i, floor);

				s.Last = doc.Lines.size() - 1;

				s.Insert = doc.Lines.size();

				doc.Sections[section] = s;

				inSection = true;

				floor = i + 1;

				continue;
			}

			Row row;

			row.Section = inSection ? section : "";

			row.Key = row.Section + "|" + tokens[0];

			row.First = row.Last = i;

			std::string joined;

			for (const std::string& token : tokens)
			{
				joined += token;

				joined += ' ';
			}

			row.Hash = Fnv(joined);

			AddRow(doc, row);

			if (!inSection && doc.Sections.count("") == 0)
			{
				Section s;

				s.First = i;

				s.Last = doc.Lines.size() - 1;

				s.Insert = doc.Lines.size();

				doc.Sections[""] = s;
			}

			floor = i + 1;
		}
	}

	// Hash de las líneas con contenido de un bloque (sin comentarios ni líneas
	// en blanco).
	uint64_t BlockHash(const Doc& doc, size_t first, size_t last)
	{
		std::string text;

		for (size_t i = first; i <= last && i < doc.Lines.size(); i++)
		{
			std::string line = Trim(doc.Lines[i]);

			if (line.empty() || IsComment(doc.Kind, line))
			{
				continue;
			}

			text += Normalize(line);

			text += '\n';
		}

		return Fnv(text);
	}

	void ParseToml(Doc& doc)
	{
		doc.Keyed = true;

		size_t floor = 0;

		for (size_t i = 0; i < doc.Lines.size(); i++)
		{
			std::string line = Trim(doc.Lines[i]);

			if (line.size() < 2 || line[0] != '[')
			{
				continue;
			}

			bool list = (line[1] == '[');

			size_t close = line.find(']');

			if (close == std::string::npos)
			{
				continue;
			}

			if (list)
			{
				// Lista de tablas: no hay clave por elemento.
				doc.Keyed = false;
			}

			Row row;

			row.Key = Trim(line.substr(list ? 2 : 1, close - (list ? 2 : 1)));

			row.First = AttachedStart(doc, i, floor);

			row.Last = doc.Lines.size() - 1;

			if (!doc.Rows.empty())
			{
				doc.Rows.back().Last = row.First - 1;
			}

			AddRow(doc, row);

			floor = i + 1;
		}

		if (doc.Rows.empty())
		{
			// Sin tablas (claves sueltas y listas en línea): se trata entero.
			doc.Keyed = false;

			return;
		}

		for (Row& row : doc.Rows)
		{
			row.Hash = BlockHash(doc, row.First, row.Last);
		}

		// Lo que va antes de la primera tabla, si tiene algo más que comentarios.
		size_t firstTable = doc.Rows[0].First;

		if (firstTable > 0 && BlockHash(doc, 0, firstTable - 1) != Fnv(""))
		{
			Row row;

			row.Key = "(inicio)";

			row.First = 0;

			row.Last = firstTable - 1;

			row.Hash = BlockHash(doc, 0, firstTable - 1);

			if (doc.Index.count(row.Key) != 0)
			{
				doc.Keyed = false;
			}

			doc.Rows.insert(doc.Rows.begin(), row);

			doc.Index.clear();

			for (size_t n = 0; n < doc.Rows.size(); n++)
			{
				doc.Index[doc.Rows[n].Key] = n;
			}
		}
	}

	void ParseIni(Doc& doc)
	{
		doc.Keyed = true;

		std::string section;

		size_t floor = 0;

		for (size_t i = 0; i < doc.Lines.size(); i++)
		{
			std::string line = Trim(doc.Lines[i]);

			if (line.empty() || IsComment(doc.Kind, line))
			{
				continue;
			}

			if (line[0] == '[' && line.back() == ']')
			{
				section = Trim(line.substr(1, line.size() - 2));

				if (doc.Sections.count(section) != 0)
				{
					doc.Keyed = false;
				}

				Section s;

				s.First = AttachedStart(doc, i, floor);

				s.Last = i;

				s.Insert = i + 1;

				doc.Sections[section] = s;

				floor = i + 1;

				continue;
			}

			size_t eq = line.find('=');

			if (eq == std::string::npos)
			{
				floor = i + 1;

				continue;
			}

			Row row;

			row.Section = section;

			row.Key = section + "/" + Trim(line.substr(0, eq));

			row.First = AttachedStart(doc, i, floor);

			row.Last = i;

			row.Hash = Fnv(Trim(line.substr(eq + 1)));

			AddRow(doc, row);

			Section& s = doc.Sections[section];

			if (s.Insert == 0 && s.Last == 0 && s.First == 0)
			{
				s.First = row.First;
			}

			s.Last = i;

			s.Insert = i + 1;

			floor = i + 1;
		}
	}

	void ParseDoc(const std::string& rel, const std::string& bytes, Doc& doc)
	{
		doc.Kind = KindOf(rel);

		if (doc.Kind == KIND_NONE || bytes.find('\0') != std::string::npos)
		{
			doc.Kind = KIND_NONE;

			return;
		}

		SplitLines(bytes, doc);

		switch (doc.Kind)
		{
			case KIND_SCRIPT:
			{
				ParseScript(doc);

				break;
			}

			case KIND_TOML:
			{
				ParseToml(doc);

				break;
			}

			case KIND_INI:
			{
				ParseIni(doc);

				break;
			}

			default:
			{
				break;
			}
		}

		if (doc.Kind == KIND_INI && doc.Rows.empty())
		{
			// Un .dat sin `clave=valor`: es un script del server con otra extensión.
			doc.Kind = KIND_SCRIPT;

			doc.Sections.clear();

			doc.Index.clear();

			ParseScript(doc);
		}

		// Un script sin filas (sólo `end`) igual puede recibir las nuevas; un
		// .toml o un .dat necesitan al menos una para saber dónde van.
		if (doc.Rows.empty() && doc.Kind != KIND_SCRIPT)
		{
			doc.Keyed = false;
		}
	}

	bool IsStatePath(const std::string& rel)
	{
		return rel.compare(0, std::strlen(kStateDir), kStateDir) == 0 || (rel.size() > 6 && rel.compare(rel.size() - 6, 6, ".nuevo") == 0);
	}

	bool ListFiles(const fs::path& root, std::vector<std::string>& files, std::string& error)
	{
		std::error_code ec;

		if (!fs::is_directory(root, ec))
		{
			error = PathToUtf8(root) + " no es una carpeta";

			return false;
		}

		for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
		{
			if (!it->is_regular_file(ec))
			{
				continue;
			}

			std::string rel = PathToUtf8(fs::relative(it->path(), root, ec));

			std::replace(rel.begin(), rel.end(), '\\', '/');

			if (!IsStatePath(rel))
			{
				files.push_back(rel);
			}
		}

		if (ec)
		{
			error = "no se pudo recorrer " + PathToUtf8(root) + ": " + ec.message();

			return false;
		}

		std::sort(files.begin(), files.end());

		return true;
	}

	bool BuildManifest(const fs::path& root, Base& base, std::string& text, std::string& error)
	{
		std::vector<std::string> files;

		if (!ListFiles(root, files, error))
		{
			return false;
		}

		text = kManifestHead;

		text += '\n';

		for (const std::string& rel : files)
		{
			std::string bytes;

			if (!ReadFile(root / Utf8Path(rel), bytes))
			{
				error = "no se pudo leer " + rel;

				return false;
			}

			Doc doc;

			ParseDoc(rel, bytes, doc);

			uint64_t hash = FileHash(doc.Kind, bytes);

			base.Files[rel] = hash;

			text += "F\t" + rel + "\t" + Hex(hash) + "\n";

			if (!doc.Keyed)
			{
				continue;
			}

			std::map<std::string, uint64_t>& rows = base.Rows[rel];

			for (const Row& row : doc.Rows)
			{
				rows[row.Key] = row.Hash;

				text += "R\t" + rel + "\t" + row.Key + "\t" + Hex(row.Hash) + "\n";
			}
		}

		base.Any = true;

		return true;
	}

	bool LoadManifest(const fs::path& path, Base& base)
	{
		std::string bytes;

		if (!ReadFile(path, bytes))
		{
			return false;
		}

		std::istringstream stream(bytes);

		std::string line;

		if (!std::getline(stream, line) || Trim(line) != kManifestHead)
		{
			return false;
		}

		while (std::getline(stream, line))
		{
			if (!line.empty() && line.back() == '\r')
			{
				line.pop_back();
			}

			std::vector<std::string> parts;

			size_t pos = 0;

			while (true)
			{
				size_t tab = line.find('\t', pos);

				parts.push_back(line.substr(pos, (tab == std::string::npos) ? std::string::npos : tab - pos));

				if (tab == std::string::npos)
				{
					break;
				}

				pos = tab + 1;
			}

			uint64_t hash = 0;

			if (parts.size() == 3 && parts[0] == "F" && ParseHex(parts[2], hash))
			{
				base.Files[parts[1]] = hash;
			}
			else if (parts.size() == 4 && parts[0] == "R" && ParseHex(parts[3], hash))
			{
				base.Rows[parts[1]][parts[2]] = hash;
			}
		}

		base.Any = true;

		return true;
	}

	std::string Stamp()
	{
		std::time_t now = std::time(nullptr);

		std::tm local = *std::localtime(&now);

		char buffer[32];

		std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", &local);

		return buffer;
	}

	struct Run
	{
		const DataUpgradeOptions* Options = nullptr;
		DataUpgradeReport* Report = nullptr;
		fs::path Factory;
		fs::path Target;
		fs::path Backup;	// carpeta de copias de esta corrida
		Base Old;
	};

	bool BackupFile(Run& run, const std::string& rel, std::string& error)
	{
		if (run.Options->DryRun)
		{
			return true;
		}

		std::error_code ec;

		fs::path destination = run.Backup / Utf8Path(rel);

		fs::create_directories(destination.parent_path(), ec);

		fs::copy_file(run.Target / Utf8Path(rel), destination, fs::copy_options::overwrite_existing, ec);

		if (ec)
		{
			error = "no se pudo guardar la copia de " + rel + ": " + ec.message();

			return false;
		}

		return true;
	}

	bool Store(Run& run, const std::string& rel, const std::string& bytes, std::string& error)
	{
		return run.Options->DryRun || WriteFile(run.Target / Utf8Path(rel), bytes, error);
	}

	void Note(Run& run, const std::string& text)
	{
		run.Report->Lines.push_back(text);
	}

	std::vector<std::string> Slice(const Doc& doc, size_t first, size_t last)
	{
		return std::vector<std::string>(doc.Lines.begin() + first, doc.Lines.begin() + std::min(last + 1, doc.Lines.size()));
	}

	// Tablas donde la clave es un índice que otros archivos nombran.
	bool IsIndexTable(const std::string& rel)
	{
		// Por ruta completa: Text/<idioma>/Item.txt son traducciones, con
		// varias filas por ítem.
		std::string path = rel;

		std::replace(path.begin(), path.end(), '\\', '/');

		return path == "Monster/Monster.txt" || path == "Item/Item.txt" || path == "Skill/Skill.txt";
	}

	// El nombre de una fila: su primer texto entre comillas.
	std::string RowName(const Doc& doc, const Row& row)
	{
		for (size_t i = row.First; i <= row.Last && i < doc.Lines.size(); i++)
		{
			const std::string& line = doc.Lines[i];

			size_t open = line.find('"');

			size_t close = (open == std::string::npos) ? std::string::npos : line.find('"', open + 1);

			if (close != std::string::npos)
			{
				return line.substr(open + 1, close - open - 1);
			}
		}

		return "";
	}

	std::string Preview(const Doc& doc, const Row& row)
	{
		std::string out;

		int count = 0;

		for (size_t i = row.First; i <= row.Last && i < doc.Lines.size(); i++)
		{
			std::string line = Trim(doc.Lines[i]);

			if (line.empty() || IsComment(doc.Kind, line))
			{
				continue;
			}

			if (++count > 4)
			{
				out += " ...";

				break;
			}

			out += (count > 1) ? " | " : "";

			out += Normalize(line);
		}

		return out;
	}

	// Mezcla por fila.  Devuelve en `edits` los cambios sobre el archivo del admin.
	void MergeRows(Run& run, const std::string& rel, const Doc& factory, const Doc& target, const std::map<std::string, uint64_t>* baseRows, std::vector<Edit>& edits)
	{
		DataUpgradeReport& report = *run.Report;

		std::set<std::string> appended;

		int different = 0;

		for (size_t n = 0; n < factory.Rows.size(); n++)
		{
			const Row& fr = factory.Rows[n];

			auto found = target.Index.find(fr.Key);

			bool inBase = (baseRows != nullptr && baseRows->count(fr.Key) != 0);

			if (found == target.Index.end())
			{
				if (inBase)
				{
					// Estaba en la versión anterior y el admin la quitó.
					continue;
				}

				Edit edit;

				edit.Order = edits.size();

				bool sectioned = (factory.Kind != KIND_TOML);

				if (sectioned && !fr.Section.empty() && target.Sections.count(fr.Section) == 0)
				{
					// La sección entera es nueva: va completa al final, una vez.
					if (appended.insert(fr.Section).second)
					{
						const Section& s = factory.Sections.at(fr.Section);

						edit.At = target.Lines.size();

						edit.Text = Slice(factory, s.First, s.Last);

						edit.Block = true;

						edits.push_back(edit);

						Note(run, rel + ": sección nueva [" + fr.Section + "]");
					}

					report.RowsAdded++;

					continue;
				}

				size_t at = std::string::npos;

				for (size_t p = n; p-- > 0 && at == std::string::npos;)
				{
					auto other = target.Index.find(factory.Rows[p].Key);

					if (factory.Rows[p].Section == fr.Section && other != target.Index.end())
					{
						at = target.Rows[other->second].Last + 1;
					}
				}

				for (size_t p = n + 1; p < factory.Rows.size() && at == std::string::npos; p++)
				{
					auto other = target.Index.find(factory.Rows[p].Key);

					if (factory.Rows[p].Section == fr.Section && other != target.Index.end())
					{
						at = target.Rows[other->second].First;
					}
				}

				if (at == std::string::npos)
				{
					auto s = target.Sections.find(fr.Section);

					at = (s == target.Sections.end()) ? target.Lines.size() : std::min(s->second.Insert, target.Lines.size());
				}

				edit.At = at;

				edit.Text = Slice(factory, fr.First, fr.Last);

				edit.Block = (fr.Last > fr.First);

				edits.push_back(edit);

				report.RowsAdded++;

				Note(run, rel + ": fila nueva " + fr.Key + " -> " + Preview(factory, fr));

				continue;
			}

			const Row& tr = target.Rows[found->second];

			if (tr.Hash == fr.Hash)
			{
				continue;
			}


			if (!inBase)
			{
				if (baseRows == nullptr)
				{
					// Sin base no se sabe quién la cambió: queda la del admin.
					different++;
				}
				else
				{
					// Fila nueva de esta versión con una clave que el admin ya usaba.
					report.Conflicts++;

					Note(run, rel + ": CONFLICTO en " + fr.Key + ": ya tenías una fila con esa clave; la de fábrica es -> " + Preview(factory, fr));
				}

				continue;
			}

			uint64_t old = baseRows->at(fr.Key);

			if (old == fr.Hash)
			{
				// La fábrica no cambió: es una edición del admin.
				continue;
			}

			if (old == tr.Hash)
			{
				Edit edit;

				edit.Order = edits.size();

				edit.At = tr.First;

				edit.Remove = tr.Last - tr.First + 1;

				edit.Text = Slice(factory, fr.First, fr.Last);

				edits.push_back(edit);

				report.RowsUpdated++;

				Note(run, rel + ": fila actualizada " + fr.Key + " -> " + Preview(factory, fr));

				continue;
			}

			report.Conflicts++;

			Note(run, rel + ": CONFLICTO en " + fr.Key + ": la editaste y esta versión también la cambió; quedó la tuya. La de fábrica es -> " + Preview(factory, fr));
		}

		if (different > 0)
		{
			Note(run, rel + ": " + std::to_string(different) + " fila(s) distintas de las de fábrica; sin base no se sabe quién las cambió y quedaron las tuyas");
		}
	}

	std::string ApplyEdits(const Doc& target, std::vector<Edit>& edits)
	{
		std::vector<std::string> lines = target.Lines;

		// De abajo hacia arriba, para que los índices originales sigan valiendo.
		// En la misma línea: primero el reemplazo y después las inserciones, en
		// orden inverso al de fábrica (cada una queda arriba de la anterior).
		std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b)
		{
			if (a.At != b.At)
			{
				return a.At > b.At;
			}

			if ((a.Remove != 0) != (b.Remove != 0))
			{
				return a.Remove != 0;
			}

			return a.Order > b.Order;
		});

		for (const Edit& edit : edits)
		{
			size_t at = std::min(edit.At, lines.size());

			if (edit.Remove != 0)
			{
				lines.erase(lines.begin() + at, lines.begin() + std::min(at + edit.Remove, lines.size()));
			}

			std::vector<std::string> text = edit.Text;

			if (edit.Block && edit.Remove == 0 && at > 0 && !Trim(lines[at - 1]).empty())
			{
				text.insert(text.begin(), "");
			}

			lines.insert(lines.begin() + at, text.begin(), text.end());
		}

		return JoinLines(lines, target.Eol, target.FinalEol);
	}

	bool UpgradeFile(Run& run, const std::string& rel, std::string& error)
	{
		DataUpgradeReport& report = *run.Report;

		fs::path source = run.Factory / Utf8Path(rel);

		fs::path destination = run.Target / Utf8Path(rel);

		std::string factoryBytes;

		if (!ReadFile(source, factoryBytes))
		{
			error = "no se pudo leer " + PathToUtf8(source);

			return false;
		}

		auto oldFile = run.Old.Files.find(rel);

		bool inBase = (oldFile != run.Old.Files.end());

		std::error_code ec;

		if (!fs::exists(destination, ec))
		{
			if (inBase)
			{
				Note(run, rel + ": lo borraste; no se repone");

				return true;
			}

			report.FilesAdded++;

			Note(run, rel + ": archivo nuevo");

			return Store(run, rel, factoryBytes, error);
		}

		std::string targetBytes;

		if (!ReadFile(destination, targetBytes))
		{
			error = "no se pudo leer " + PathToUtf8(destination);

			return false;
		}

		Doc factory;

		ParseDoc(rel, factoryBytes, factory);

		uint64_t factoryHash = FileHash(factory.Kind, factoryBytes);

		uint64_t targetHash = FileHash(factory.Kind, targetBytes);

		if (factoryHash == targetHash)
		{
			return true;
		}

		if (inBase && oldFile->second == factoryHash)
		{
			// La fábrica no cambió desde la última vez: es una edición del admin.
			return true;
		}

		if (inBase && oldFile->second == targetHash)
		{
			// El admin no lo tocó: pasa a ser el de esta versión.
			report.FilesReplaced++;

			Note(run, rel + ": actualizado (no lo habías editado)");

			return BackupFile(run, rel, error) && Store(run, rel, factoryBytes, error);
		}

		Doc target;

		ParseDoc(rel, targetBytes, target);

		if (factory.Keyed && target.Keyed)
		{
			auto oldRows = run.Old.Rows.find(rel);

			std::vector<Edit> edits;

			MergeRows(run, rel, factory, target, (oldRows == run.Old.Rows.end()) ? nullptr : &oldRows->second, edits);

			if (edits.empty())
			{
				return true;
			}

			report.FilesMerged++;

			return BackupFile(run, rel, error) && Store(run, rel, ApplyEdits(target, edits), error);
		}

		if (!run.Old.Any)
		{
			Note(run, rel + ": distinto del de fábrica; sin base no se sabe quién lo cambió y quedó el tuyo");

			return true;
		}

		// Lo tocaron los dos y no se puede mezclar por fila.
		report.FilesPending++;

		Note(run, rel + ": lo editaste y esta versión también lo cambió; quedó el tuyo y el de fábrica está en " + rel + ".nuevo");

		std::string existing;

		if (ReadFile(run.Target / Utf8Path(rel + ".nuevo"), existing) && existing == factoryBytes)
		{
			return true;
		}

		return Store(run, rel + ".nuevo", factoryBytes, error);
	}
}

// Índices ocupados (ver DataUpgradeReport::KeyClashes).  Se mira en cada
// corrida, haya o no algo que traer, comparando la fábrica con el destino.
// `base` es la base de esta corrida (nullptr si la fábrica es la misma de la
// última vez): una fila del admin que es la de la base no es suya, es la de la
// versión anterior y se actualiza sola (un ítem que cambió de nombre).
static void CheckIndexTables(const fs::path& factoryDir, const fs::path& targetDir, const std::vector<std::string>& files, const Base* base, DataUpgradeReport& report)
{
	for (const std::string& rel : files)
	{
		if (!IsIndexTable(rel))
		{
			continue;
		}

		std::string factoryBytes, targetBytes;

		if (!ReadFile(factoryDir / Utf8Path(rel), factoryBytes) || !ReadFile(targetDir / Utf8Path(rel), targetBytes))
		{
			continue;
		}

		Doc factory, target;

		ParseDoc(rel, factoryBytes, factory);

		ParseDoc(rel, targetBytes, target);

		for (const Row& fr : factory.Rows)
		{
			auto found = target.Index.find(fr.Key);

			if (found == target.Index.end())
			{
				continue;
			}

			if (base != nullptr)
			{
				auto baseFile = base->Rows.find(rel);

				if (baseFile != base->Rows.end())
				{
					auto baseRow = baseFile->second.find(fr.Key);

					if (baseRow != baseFile->second.end() && baseRow->second == target.Rows[found->second].Hash)
					{
						continue;
					}
				}
			}

			// La misma clave con otro nombre: el índice está ocupado por otra
			// cosa (un monstruo o un ítem propio del admin).
			const std::string mine = RowName(target, target.Rows[found->second]), theirs = RowName(factory, fr);

			if (!mine.empty() && !theirs.empty() && mine != theirs)
			{
				report.KeyClashes.push_back(rel + ": el índice " + fr.Key + " es \"" + mine + "\" en tus datos y \"" + theirs + "\" en esta versión");
			}
		}
	}
}

bool DataUpgradeRun(const DataUpgradeOptions& options, DataUpgradeReport& report, std::string& error)
{
	Run run;

	run.Options = &options;

	run.Report = &report;

	run.Factory = Utf8Path(options.Factory);

	run.Target = Utf8Path(options.Target);

	std::error_code ec;

	if (!fs::is_directory(run.Target, ec))
	{
		error = options.Target + " no es una carpeta";

		return false;
	}

	if (fs::equivalent(run.Factory, run.Target, ec))
	{
		error = "la fábrica y el destino son la misma carpeta";

		return false;
	}

	Base current;

	std::string manifest;

	if (!BuildManifest(run.Factory, current, manifest, error))
	{
		return false;
	}

	std::vector<std::string> factoryFiles;

	for (const auto& file : current.Files)
	{
		factoryFiles.push_back(file.first);
	}

	fs::path state = run.Target / kStateDir;

	fs::path manifestPath = state / "manifest.txt";

	std::string stored;

	if (ReadFile(manifestPath, stored) && stored == manifest)
	{
		// Los datos de fábrica son los mismos de la última vez: nada que traer.
		CheckIndexTables(run.Factory, run.Target, factoryFiles, nullptr, report);

		return true;
	}

	if (!LoadManifest(manifestPath, run.Old))
	{
		std::vector<std::string> candidates;

		if (!options.Baseline.empty())
		{
			candidates.push_back(options.Baseline);
		}

		candidates.insert(candidates.end(), options.Baselines.begin(), options.Baselines.end());

		if (candidates.size() == 1)
		{
			LoadManifest(Utf8Path(candidates[0]), run.Old);
		}
		else if (candidates.size() > 1)
		{
			// Varias líneas posibles: gana la que más archivos y filas tiene
			// iguales a los del destino (en un empate, la primera).
			Base mine;

			std::string unused;

			if (!BuildManifest(run.Target, mine, unused, error))
			{
				return false;
			}

			size_t best = 0;

			bool any = false;

			for (const std::string& candidate : candidates)
			{
				Base base;

				if (!LoadManifest(Utf8Path(candidate), base))
				{
					continue;
				}

				size_t score = 0;

				for (const auto& file : mine.Files)
				{
					auto same = base.Files.find(file.first);

					score += (same != base.Files.end() && same->second == file.second) ? 1 : 0;
				}

				for (const auto& file : mine.Rows)
				{
					auto rows = base.Rows.find(file.first);

					if (rows == base.Rows.end())
					{
						continue;
					}

					for (const auto& row : file.second)
					{
						auto same = rows->second.find(row.first);

						score += (same != rows->second.end() && same->second == row.second) ? 1 : 0;
					}
				}

				if (!any || score > best)
				{
					any = true;

					best = score;

					run.Old = base;

					report.BaselineUsed = candidate;
				}
			}
		}
	}

	CheckIndexTables(run.Factory, run.Target, factoryFiles, run.Old.Any ? &run.Old : nullptr, report);

	report.NoBaseline = !run.Old.Any;

	run.Backup = state / "backup" / Stamp();

	for (const auto& file : current.Files)
	{
		if (!UpgradeFile(run, file.first, error))
		{
			return false;
		}
	}

	if (options.DryRun)
	{
		return true;
	}

	if (!WriteFile(manifestPath, manifest, error))
	{
		return false;
	}

	if (!report.Lines.empty())
	{
		std::ofstream log(state / "upgrade.log", std::ios::binary | std::ios::app);

		log << "== " << Stamp() << "\n";

		for (const std::string& line : report.Lines)
		{
			log << line << "\n";
		}
	}

	return true;
}

bool DataUpgradeWriteManifest(const std::string& dataDir, const std::string& outFile, std::string& error)
{
	Base base;

	std::string manifest;

	return BuildManifest(Utf8Path(dataDir), base, manifest, error) && WriteFile(Utf8Path(outFile), manifest, error);
}

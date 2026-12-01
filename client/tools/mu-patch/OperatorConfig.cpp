#include "OperatorConfig.h"

#include "update/Json.h"

#include <vector>

namespace MuPatch {

namespace {

bool ReadString(const Update::JsonValue& root, const char* key, std::string& out, std::string* error)
{
	const Update::JsonValue* v = root.Find(key);
	if (!v || v->IsNull()) return true;
	if (!v->IsString())
	{
		if (error) *error = std::string(key) + " tiene que ser un texto";
		return false;
	}
	if (!v->AsString().empty()) out = v->AsString();
	return true;
}

bool ReadList(const Update::JsonValue& root, const char* key, std::vector<std::string>& out, std::string* error)
{
	const Update::JsonValue* v = root.Find(key);
	if (!v || v->IsNull()) return true;
	if (!v->IsArray())
	{
		if (error) *error = std::string(key) + " tiene que ser una lista";
		return false;
	}
	std::vector<std::string> items;
	for (const Update::JsonValue& item : v->Items())
	{
		if (!item.IsString())
		{
			if (error) *error = std::string(key) + " tiene que ser una lista de textos";
			return false;
		}
		if (!item.AsString().empty()) items.push_back(item.AsString());
	}
	if (!items.empty()) out = items;
	return true;
}

Update::JsonValue Section(const std::string& state, const std::string& message, std::int64_t time)
{
	Update::JsonValue s = Update::JsonValue::MakeObject();
	s.Set("state", Update::JsonValue::MakeString(state));
	s.Set("message", Update::JsonValue::MakeString(message));
	if (time) s.Set("time", Update::JsonValue::MakeInt(time));
	return s;
}

} // namespace

bool ApplyOperatorConfig(const std::string& text, Update::Announce& inout, std::string* error)
{
	Update::JsonValue root;
	std::string why;
	if (!Update::ParseJson(text, root, &why))
	{
		if (error) *error = "JSON no válido: " + why;
		return false;
	}
	if (!root.IsObject())
	{
		if (error) *error = "tiene que ser un objeto JSON";
		return false;
	}
	Update::Announce next = inout;
	if (!ReadList(root, "connectServers", next.connectServers, error)) return false;
	if (!ReadList(root, "patchUrls", next.patchUrls, error)) return false;
	if (!ReadString(root, "news", next.news, error)) return false;
	if (!ReadString(root, "web", next.web, error)) return false;
	if (const Update::JsonValue* base = root.Find("base"))
	{
		if (!base->IsNull())
		{
			if (!base->IsObject())
			{
				if (error) *error = "base tiene que ser un objeto";
				return false;
			}
			if (!ReadString(*base, "source", next.baseSource, error)) return false;
			if (!ReadString(*base, "tag", next.baseTag, error)) return false;
			if (!ReadString(*base, "key", next.baseKey, error)) return false;
		}
	}
	// Mismas reglas que el launcher: un valor que no aceptaría no se publica.
	Update::Announce check = next;
	check.sequence = 1;
	if (!Update::ParseAnnounce(Update::DumpAnnounce(check), check, &why))
	{
		if (error) *error = why;
		return false;
	}
	inout = next;
	return true;
}

std::string DumpWatchStatus(const WatchStatus& status, std::int64_t now)
{
	Update::JsonValue root = Update::JsonValue::MakeObject();
	root.Set("updated", Update::JsonValue::MakeInt(now));
	root.Set("patches", Section(status.patchesState, status.patchesMessage, status.patchesTime));
	root.Set("launcher", Section(status.launcherState, status.launcherMessage, 0));
	root.Set("config", Section(status.configState, status.configMessage, 0));
	return root.Dump();
}

} // namespace MuPatch

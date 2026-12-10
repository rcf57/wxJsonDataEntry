/*-----------------------------------------------------------------------------
 | Title:       jsonsetdef.cpp
 | Purpose:     JSON settings definitions and registry implementation.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/jsonsetdef.h"
#include "internal/utils.h"

#include <cctype>
#include <wx/ffile.h>
#include <wx/log.h>
#include <wx/translation.h>
#include <json/json.h>

namespace wxJDE
{
	namespace
	{
		std::string EscapeJsonContent(const wxString& str)
		{
			const std::string utf8 = detail::ToUtf8(str);
			const std::string quoted = Json::valueToQuotedString(utf8.c_str());
			if (quoted.size() >= 2 && quoted.front() == '"' && quoted.back() == '"')
				return quoted.substr(1, quoted.size() - 2);
			return utf8;
		}
	}

	wxString JsonSettingsDef::GetResolvedJson() const
	{
		if (m_params.empty())
			return m_jsonTemplate;

		const std::string tpl = detail::ToUtf8(m_jsonTemplate);
		std::string out;
		out.reserve(tpl.size() + m_params.size() * 32);

		bool inString = false;
		bool escaped = false;

		for (size_t i = 0; i < tpl.size(); )
		{
			const char c = tpl[i];

			if (inString)
			{
				if (escaped)
				{
					out.push_back(c);
					escaped = false;
					++i;
					continue;
				}
				if (c == '\\')
				{
					out.push_back(c);
					escaped = true;
					++i;
					continue;
				}
				if (c == '"')
				{
					inString = false;
					out.push_back(c);
					++i;
					continue;
				}
			}
			else if (c == '"')
			{
				inString = true;
				out.push_back(c);
				++i;
				continue;
			}

			if (c == '@' && i + 1 < tpl.size() &&
				std::isdigit(static_cast<unsigned char>(tpl[i + 1])))
			{
				size_t j = i + 1;
				size_t index = 0;
				while (j < tpl.size() && std::isdigit(static_cast<unsigned char>(tpl[j])))
				{
					index = index * 10 + static_cast<size_t>(tpl[j] - '0');
					++j;
				}

				if (index >= 1 && index <= m_params.size())
				{
					const std::string content = EscapeJsonContent(m_params[index - 1]);
					if (inString)
					{
						// Already inside JSON quotes (e.g. "@1")
						out.append(content);
					}
					else
					{
						// Unquoted placeholder (e.g. "title": @1)
						out.push_back('"');
						out.append(content);
						out.push_back('"');
					}
					i = j;
					continue;
				}
			}

			out.push_back(c);
			++i;
		}

		return detail::FromUtf8(out);
	}

	SettingsRegistry& SettingsRegistry::Get()
	{
		static SettingsRegistry instance;
		return instance;
	}

	void SettingsRegistry::Register(const wxString& name, const JsonSettingsDef& def)
	{
		const wxString key = name.Lower();
		const auto it = m_definitions.find(key);
		if (it != m_definitions.end())
		{
			wxLogWarning(wxS("wxJDE: overwriting settings definition '%s'."), name);
			it->second = def;
		}
		else
		{
			m_definitions.emplace(key, def);
		}
	}

	void SettingsRegistry::RegisterJson(const wxString& name, const wxString& json)
	{
		Register(name, JsonSettingsDef(json));
	}

	bool SettingsRegistry::RegisterFromFile(const wxString& name, const wxString& filePath, wxString* err)
	{
		const wxString json = LoadJsonFromFile(filePath, err);
		if (json.IsEmpty())
			return false;

		RegisterJson(name, json);
		return true;
	}

	bool SettingsRegistry::Has(const wxString& name) const
	{
		return m_definitions.find(name.Lower()) != m_definitions.end();
	}

	wxString SettingsRegistry::GetJson(const wxString& name) const
	{
		const auto it = m_definitions.find(name.Lower());
		if (it != m_definitions.end())
			return detail::ExpandHexValuesInString(it->second.GetResolvedJson());

		wxLogWarning(wxS("wxJDE: settings definition '%s' not found."), name);
		return wxS("{}");
	}

	bool SettingsRegistry::Unregister(const wxString& name)
	{
		return m_definitions.erase(name.Lower()) > 0;
	}

	void SettingsRegistry::Clear()
	{
		m_definitions.clear();
	}

	wxString SettingsRegistry::LoadJsonFromFile(const wxString& filePath, wxString* err)
	{
		wxFFile file;
		if (!file.Open(filePath, wxS("rb")))
		{
			if(err)
				*err = wxString::Format(_("Unable to open JSON file: %s"), filePath);

			return wxEmptyString;
		}

		wxString content;
		if (!file.ReadAll(&content, wxConvUTF8))
		{
			if (err)
				*err = wxString::Format(_("Unable to read JSON file: %s"), filePath);

			return wxEmptyString;
		}

		content = detail::ExpandHexValuesInString(content);
		if (!detail::ValidateJsonString(content, err))
			return wxEmptyString;

		return content;
	}
}
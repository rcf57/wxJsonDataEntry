/*-----------------------------------------------------------------------------
 | Title:       jsonsetdef.h
 | Purpose:     JSON settings definitions and registry (compile-time and runtime).
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#include <map>
#include <utility>
#include <vector>

#include <wx/string.h>
#include "wxjde/export.h"

namespace wxJDE
{
	class WXJDE_API JsonSettingsDef
	{
	public:
		JsonSettingsDef() = default;

		template <typename... ARGS>
		explicit JsonSettingsDef(wxString jsonTemplate, ARGS&&... args)
			: m_jsonTemplate(std::move(jsonTemplate))
			, m_params{ wxString(std::forward<ARGS>(args))... }
		{
		}

		wxString GetResolvedJson() const;
		bool IsEmpty() const { return m_jsonTemplate.IsEmpty(); }

	private:
		wxString m_jsonTemplate;
		std::vector<wxString> m_params;
	};

	class WXJDE_API SettingsRegistry
	{
	public:
		static SettingsRegistry& Get();

		void Register(const wxString& name, const JsonSettingsDef& def);
		void RegisterJson(const wxString& name, const wxString& json);
		bool RegisterFromFile(const wxString& name, const wxString& filePath, wxString* err = nullptr);

		bool Has(const wxString& name) const;
		wxString GetJson(const wxString& name) const;

		bool Unregister(const wxString& name);
		void Clear();

		static wxString LoadJsonFromFile(const wxString& filePath, wxString* err = nullptr);

	private:
		SettingsRegistry() = default;
		std::map<wxString, JsonSettingsDef> m_definitions;
	};

	// Convenience helper matching legacy usage
	inline wxString GenerateSettingsJson(const wxString& name)
	{
		return SettingsRegistry::Get().GetJson(name);
	}
}

#define WXJDE_CONCAT_IMPL(a, b) a##b
#define WXJDE_CONCAT(a, b) WXJDE_CONCAT_IMPL(a, b)

#define REG_JSON_SETTINGS(name, ...)                                                      \
	namespace {                                                                           \
		struct WXJDE_CONCAT(wxJDE_Registrar_, name) {                                     \
			WXJDE_CONCAT(wxJDE_Registrar_, name)() {                                      \
				wxJDE::SettingsRegistry::Get().Register(                                  \
					wxString::FromUTF8(#name),                                            \
					wxJDE::JsonSettingsDef(__VA_ARGS__));                                 \
			}                                                                             \
		};                                                                                \
		static const WXJDE_CONCAT(wxJDE_Registrar_, name)                                 \
			WXJDE_CONCAT(wxJDE_RegistrarInstance_, name);                                 \
	}
    
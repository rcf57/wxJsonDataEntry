/**
 * @file jsonsetdef.h
 * @brief JSON settings definitions, runtime registry and registration macro.
 * @details Supports reusable JSON templates, optional string substitutions,
 *          loading definitions from files and static registration through
 *          @c REG_JSON_SETTINGS.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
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
		/// @brief Creates an empty settings definition.
		JsonSettingsDef() = default;

		/**
		 * @brief Creates a settings definition from a JSON template and substitutions.
		 * @tparam ARGS Types of the values converted to wxString substitutions.
		 * @param jsonTemplate JSON text containing the template placeholders.
		 * @param args Values substituted into the template by the implementation.
		 */
		template <typename... ARGS>
		explicit JsonSettingsDef(wxString jsonTemplate, ARGS&&... args)
			: m_jsonTemplate(std::move(jsonTemplate))
			, m_params{ wxString(std::forward<ARGS>(args))... }
		{
		}

		/// @brief Returns the JSON template after applying its stored substitutions.
		wxString GetResolvedJson() const;
		/// @brief Checks whether this definition has an empty JSON template.
		/// @return @c true if the template is empty.
		bool IsEmpty() const { return m_jsonTemplate.IsEmpty(); }

	private:
		wxString m_jsonTemplate;
		std::vector<wxString> m_params;
	};

	class WXJDE_API SettingsRegistry
	{
	public:
		/// @brief Returns the process-wide settings registry instance.
		static SettingsRegistry& Get();

		/// @brief Registers or replaces a named settings definition.
		/// @param name Registry key used to retrieve the definition.
		/// @param def Definition to store.
		void Register(const wxString& name, const JsonSettingsDef& def);
		/// @brief Registers or replaces a definition from raw JSON text.
		/// @param name Registry key used to retrieve the definition.
		/// @param json JSON settings schema.
		void RegisterJson(const wxString& name, const wxString& json);
		/**
		 * @brief Loads and registers a settings definition from a file.
		 * @param name Registry key used to retrieve the definition.
		 * @param filePath Path to the JSON file.
		 * @param err Optional output receiving an error description.
		 * @return @c true if the file was loaded and registered successfully.
		 */
		bool RegisterFromFile(const wxString& name, const wxString& filePath, wxString* err = nullptr);

		/// @brief Checks whether a definition is registered under the given name.
		/// @param name Registry key.
		/// @return @c true if the key exists.
		bool Has(const wxString& name) const;
		/// @brief Returns the resolved JSON associated with a registered name.
		/// @param name Registry key.
		/// @return Resolved JSON, or an empty string if the name is not registered.
		wxString GetJson(const wxString& name) const;

		/// @brief Removes one definition from the registry.
		/// @param name Registry key to remove.
		/// @return @c true if a definition was removed.
		bool Unregister(const wxString& name);
		/// @brief Removes all registered settings definitions.
		void Clear();

		/**
		 * @brief Loads JSON text from a file.
		 * @param filePath Path to the JSON file.
		 * @param err Optional output receiving an error description.
		 * @return File contents, or an empty string if loading fails.
		 */
		static wxString LoadJsonFromFile(const wxString& filePath, wxString* err = nullptr);

	private:
		SettingsRegistry() = default;
		std::map<wxString, JsonSettingsDef> m_definitions;
	};

	/**
	 * @brief Convenience function returning the resolved JSON for a registered definition.
	 * @param name Name of the settings definition in @ref SettingsRegistry.
	 * @return Resolved JSON, or an empty string when the name is not registered.
	 */
	inline wxString GenerateSettingsJson(const wxString& name)
	{
		return SettingsRegistry::Get().GetJson(name);
	}
}

#define WXJDE_CONCAT_IMPL(a, b) a##b
#define WXJDE_CONCAT(a, b) WXJDE_CONCAT_IMPL(a, b)

/**
 * @brief Registers a named JSON settings definition during static initialization.
 * @details Expands to an internal registrar object whose constructor adds a
 *          @ref wxJDE::JsonSettingsDef to @ref wxJDE::SettingsRegistry. The
 *          macro's @c name token is also used as the registry key.
 * @param name Identifier token used as the registry name.
 * @param ... JSON template and optional substitution arguments.
 */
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
    
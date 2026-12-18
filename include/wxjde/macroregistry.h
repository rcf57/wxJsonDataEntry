/**
 * @file macroregistry.h
 * @brief Registry for expanding application-defined macros in JSON settings.
 * @details Macro callbacks can receive an optional argument and an opaque
 *          application context, allowing schemas to obtain runtime values or
 *          choice lists when a data-entry interface is created.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
 */
#pragma once

#include <functional>
#include <unordered_map>

#include <wx/arrstr.h>
#include <wx/string.h>
#include "wxjde/export.h"

namespace wxJDE
{
	class WXJDE_API MacroRegistry
	{
	public:
		/**
		 * @brief Callback that expands a macro to a string value.
		 * @param arg Optional argument specified in the macro expression.
		 * @param userContext Opaque application context supplied by the item manager.
		 * @return Expanded string value.
		 */
		using MacroCallback = std::function<wxString(const wxString& arg, void* userContext)>;
		/**
		 * @brief Callback that provides the choices for an option-list macro.
		 * @param arg Optional argument specified in the macro expression.
		 * @param userContext Opaque application context supplied by the item manager.
		 * @return Array of choice strings.
		 */
		using ChoicesCallback = std::function<wxArrayString(const wxString& arg, void* userContext)>;

		/// @brief Returns the process-wide macro registry instance.
		static MacroRegistry& Get();

		/// @brief Registers or replaces a string-expansion callback.
		/// @param name Macro name, without placeholder delimiters.
		/// @param callback Function used to expand the macro.
		void Register(const wxString& name, MacroCallback callback);
		/// @brief Registers or replaces a callback that supplies an array of choices.
		/// @param name Macro name, without placeholder delimiters.
		/// @param callback Function used to generate the choices.
		void RegisterChoices(const wxString& name, ChoicesCallback callback);
		/// @brief Removes a registered macro.
		/// @param name Macro name.
		/// @return @c true if a macro was found and removed.
		bool Unregister(const wxString& name);
		/// @brief Checks whether a macro name is registered.
		/// @param name Macro name.
		/// @return @c true if the macro exists.
		bool Has(const wxString& name) const;
		/// @brief Removes all registered macros.
		void Clear();

		/**
		 * @brief Expands registered macro expressions in a string.
		 * @details Supports @c ${NAME} and @c ${NAME:arg} expressions. The supplied
		 *          user context is forwarded unchanged to the matching callback.
		 * @param input Input text containing zero or more macro expressions.
		 * @param userContext Optional application context passed to callbacks.
		 * @return Text with recognized macro expressions expanded.
		 */
		wxString Expand(const wxString& input, void* userContext = nullptr) const;

	private:
		MacroRegistry() = default;
		std::unordered_map<wxString, MacroCallback> m_macros;
	};
}

/*-----------------------------------------------------------------------------
 | Title:       macroregistry.h
 | Purpose:     Extensible macro expansion registry for JSON settings.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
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
		// Callback signature: receives optional macro argument (e.g. "arg" in ${NAME:arg})
		// and optional userContext pointer passed to IItemManager / Dialog / Wizard.
		using MacroCallback = std::function<wxString(const wxString& arg, void* userContext)>;
		using ChoicesCallback = std::function<wxArrayString(const wxString& arg, void* userContext)>;

		static MacroRegistry& Get();

		void Register(const wxString& name, MacroCallback callback);
		void RegisterChoices(const wxString& name, ChoicesCallback callback);
		bool Unregister(const wxString& name);
		bool Has(const wxString& name) const;
		void Clear();

		// Expands ${NAME}, ${NAME:arg} occurrences inside input.
		wxString Expand(const wxString& input, void* userContext = nullptr) const;

	private:
		MacroRegistry() = default;
		std::unordered_map<wxString, MacroCallback> m_macros;
	};
}

/*-----------------------------------------------------------------------------
 | Title:       macroregistry.cpp
 | Purpose:     Extensible macro expansion registry implementation.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/macroregistry.h"
#include "internal/utils.h"

#include <wx/log.h>

namespace wxJDE
{
	MacroRegistry& MacroRegistry::Get()
	{
		static MacroRegistry instance;
		return instance;
	}

	void MacroRegistry::Register(const wxString& name, MacroCallback callback)
	{
		if (!name.IsEmpty() && callback)
			m_macros[name.Upper()] = std::move(callback);
	}

	void MacroRegistry::RegisterChoices(const wxString& name, ChoicesCallback callback)
	{
		if (!name.IsEmpty() && callback)
		{
			Register(name, [cb = std::move(callback)](const wxString& arg, void* ctx) -> wxString
			{
				const wxArrayString items = cb(arg, ctx);
				return wxJoin(items, '|', '\0');
			});
		}
	}

	bool MacroRegistry::Unregister(const wxString& name)
	{
		return m_macros.erase(name.Upper()) > 0;
	}

	bool MacroRegistry::Has(const wxString& name) const
	{
		return m_macros.find(name.Upper()) != m_macros.end();
	}

	void MacroRegistry::Clear()
	{
		m_macros.clear();
	}

	wxString MacroRegistry::Expand(const wxString& input, void* userContext) const
	{
		if (input.IsEmpty())
			return input;

		wxString out;
		out.Alloc(input.Length());

		const size_t len = input.Length();
		for (size_t i = 0; i < len; )
		{
			bool isMacro = false;
			if (i + 2 < len && input[i] == '$' && input[i + 1] == '{')
				isMacro = true;

			if (isMacro)
			{
				const size_t start = i + 2;
				const int closeIdx = input.Mid(start).Find('}');
				if (closeIdx != wxNOT_FOUND)
				{
					const wxString expr = input.Mid(start, static_cast<size_t>(closeIdx));
					wxString macroName = expr;
					wxString macroArg;

					const int colonPos = expr.Find(':');
					if (colonPos != wxNOT_FOUND)
					{
						macroName = expr.Left(static_cast<size_t>(colonPos));
						macroArg = expr.Mid(static_cast<size_t>(colonPos + 1));
					}

					macroName = detail::TrimCopy(macroName).Upper();
					macroArg = detail::TrimCopy(macroArg);

					const auto it = m_macros.find(macroName);
					if (it != m_macros.end())
					{
						out << it->second(macroArg, userContext);
						i = start + static_cast<size_t>(closeIdx) + 1;
						continue;
					}

					wxLogWarning(wxS("wxJDE: macro '%s' is not registered."), macroName);
				}
			}

			out << input[i];
			++i;
		}

		return out;
	}
}

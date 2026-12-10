/*-----------------------------------------------------------------------------
 | Title:       disableif.h
 | Purpose:     Evaluates declarative disable_if boolean/comparison expressions.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#include <functional>
#include <wx/string.h>
#include <wx/variant.h>

namespace wxJDE::detail
{
	using PropertyLookupFn = std::function<wxVariant(const wxString& path)>;

	bool EvaluateDisableIf(const wxString& expr, const PropertyLookupFn& lookup);
}

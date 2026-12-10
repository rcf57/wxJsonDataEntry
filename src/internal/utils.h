/*-----------------------------------------------------------------------------
 | Title:       utils.h
 | Purpose:     Internal string, validation and JSON helper utilities.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#include <string>
#include <wx/arrstr.h>
#include <wx/datetime.h>
#include <wx/string.h>
#include <json/json.h>

namespace wxJDE::detail
{
	wxString GetAppTitleFallback();

	// String helpers
	wxString TrimCopy(const wxString& str);
	wxString FromUtf8(const std::string& str);
	std::string ToUtf8(const wxString& str);
	wxString NormalizeString(const std::string& str);
	wxString NormalizeString(const wxString& str);

	void Split(wxArrayString& out, const wxString& str, const wxString& delimiters,
		bool trim = true, bool skipEmpty = true);

	bool ToBool(const wxString& str);

	// Numeric / lexical classifiers (used by disable_if and JSON serialization)
	bool IsNumber(const wxString& str);
	bool IsInteger(const wxString& str);
	bool IsLabel(const wxString& str);

	// Validation helpers
	bool ValidatePath(const wxString& path);
	bool ValidateEmail(const wxString& emailList);
	bool IsValidEndpoint(const wxString& addr, bool requirePort = false);
	bool ValidateUrl(const wxString& url, bool requirePort = false);
	bool ParseDate(const wxString& str, wxDateTime* out = nullptr);

	// JSON helpers
	wxString ExpandHexValuesInString(const wxString& json);
	bool ParseJson(const wxString& json, Json::Value& out, wxString* err = nullptr);
	bool ValidateJsonString(const wxString& json, wxString* err = nullptr);
	bool ValidateAndFormatJsonString(wxString* json, wxString* err = nullptr);
	wxString JsonToString(const Json::Value& root, bool styled = true);
}

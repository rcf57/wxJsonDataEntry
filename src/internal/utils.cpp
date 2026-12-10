/*-----------------------------------------------------------------------------
 | Title:       utils.cpp
 | Purpose:     Internal string, validation and JSON helper utilities.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "internal/utils.h"

#include <cctype>
#include <memory>
#include <wx/app.h>
#include <wx/tokenzr.h>
#include <wx/uri.h>

namespace wxJDE::detail
{
	wxString GetAppTitleFallback()
	{
		if (wxTheApp)
		{
			wxString name = wxTheApp->GetAppDisplayName();
			if (!name.IsEmpty())
				return name;
		}
		return wxS("wxJsonDataEntry");
	}

	wxString TrimCopy(const wxString& str)
	{
		wxString s = str;
		s.Trim(true);
		s.Trim(false);
		return s;
	}

	wxString FromUtf8(const std::string& str)
	{
		return wxString::FromUTF8(str.data(), str.size());
	}

	std::string ToUtf8(const wxString& str)
	{
		const wxScopedCharBuffer buf = str.utf8_str();
		return std::string(buf.data(), buf.length());
	}

	wxString NormalizeString(const std::string& str)
	{
		return TrimCopy(FromUtf8(str));
	}

	wxString NormalizeString(const wxString& str)
	{
		return TrimCopy(str);
	}

	void Split(wxArrayString& out, const wxString& str, const wxString& delimiters,
		bool trim, bool skipEmpty)
	{
		out.Clear();
		wxStringTokenizer tkz(str, delimiters,
			skipEmpty ? wxTOKEN_STRTOK : wxTOKEN_RET_EMPTY_ALL);

		while (tkz.HasMoreTokens())
		{
			wxString token = tkz.GetNextToken();
			if (trim)
				token = TrimCopy(token);
			if (skipEmpty && token.IsEmpty())
				continue;
			out.Add(token);
		}
	}

	bool ToBool(const wxString& str)
	{
		const wxString s = TrimCopy(str).Lower();
		return s == wxS("true") || s == wxS("1") || s == wxS("yes") || s == wxS("on");
	}

	bool IsNumber(const wxString& str)
	{
		const wxString s = TrimCopy(str);
		if (s.IsEmpty())
			return false;

		double d = 0.0;
		return s.ToCDouble(&d);
	}

	bool IsInteger(const wxString& str)
	{
		const wxString s = TrimCopy(str);
		if (s.IsEmpty())
			return false;

		wxLongLong_t v = 0;
		return s.ToLongLong(&v, 10);
	}

	bool IsLabel(const wxString& str)
	{
		const wxString s = TrimCopy(str);
		if (s.IsEmpty())
			return false;

		const wxUniChar first = s[0];
		if (!(wxIsalpha(first) || first == '_'))
			return false;

		for (size_t i = 1; i < s.Length(); ++i)
		{
			const wxUniChar ch = s[i];
			if (!(wxIsalnum(ch) || ch == '_' || ch == '-' || ch == '.'))
				return false;
		}
		return true;
	}

	static bool ValidateSinglePath(const wxString& rawPath)
	{
		const wxString p = TrimCopy(rawPath);
		if (p.IsEmpty())
			return false;

		// Reject control characters and characters invalid across file systems
		for (size_t i = 0; i < p.Length(); ++i)
		{
			const wxUniChar ch = p[i];
			if (ch.GetValue() < 32)
				return false;

			if (ch == '"' || ch == '<' || ch == '>' || ch == '|' || ch == '*' || ch == '?')
				return false;

#ifdef __WXMSW__
			// ':' is only valid as drive letter separator at index 1 (e.g. C:\...)
			if (ch == ':' && i != 1)
				return false;
#endif
		}
		return true;
	}

	bool ValidatePath(const wxString& path)
	{
		const wxString trimmed = TrimCopy(path);
		if (trimmed.IsEmpty())
			return false;

		// Support ';' separated paths (used by FILES_ITEM)
		if (trimmed.Contains(wxS(";")))
		{
			wxArrayString parts;
			Split(parts, trimmed, wxS(";"), true, true);
			if (parts.IsEmpty())
				return false;
			for (const auto& part : parts)
			{
				if (!ValidateSinglePath(part))
					return false;
			}
			return true;
		}

		return ValidateSinglePath(trimmed);
	}

	static bool ValidateSingleEmail(const wxString& rawEmail)
	{
		const wxString email = TrimCopy(rawEmail);
		if (email.IsEmpty() || email.Contains(wxS(" ")))
			return false;

		const int atPos = email.Find('@');
		if (atPos <= 0 || atPos != email.Find('@', true))
			return false;

		const wxString local = email.Left(static_cast<size_t>(atPos));
		const wxString domain = email.Mid(static_cast<size_t>(atPos + 1));

		if (local.IsEmpty() || domain.IsEmpty())
			return false;
		if (local.StartsWith(wxS(".")) || local.EndsWith(wxS(".")) || local.Contains(wxS("..")))
			return false;
		if (domain.StartsWith(wxS(".")) || domain.EndsWith(wxS(".")) || domain.Contains(wxS("..")))
			return false;
		if (!domain.Contains(wxS(".")))
			return false;

		return true;
	}

	bool ValidateEmail(const wxString& emailList)
	{
		wxArrayString addresses;
		Split(addresses, emailList, wxS(";,"), true, true);
		if (addresses.IsEmpty())
			return false;

		for (const auto& addr : addresses)
		{
			if (!ValidateSingleEmail(addr))
				return false;
		}
		return true;
	}

	static bool IsValidPort(const wxString& portStr)
	{
		if (portStr.IsEmpty())
			return false;

		for (size_t i = 0; i < portStr.Length(); ++i)
		{
			if (!wxIsdigit(portStr[i]))
				return false;
		}

		long port = 0;
		if (!portStr.ToLong(&port))
			return false;

		return port >= 1 && port <= 65535;
	}

	static bool IsValidHostOrIp(const wxString& host)
	{
		if (host.IsEmpty() || host.Contains(wxS(" ")) || host.Contains(wxS("/")))
			return false;

		if (host.StartsWith(wxS(".")) || host.EndsWith(wxS(".")) || host.Contains(wxS("..")))
			return false;

		for (size_t i = 0; i < host.Length(); ++i)
		{
			const wxUniChar ch = host[i];
			if (!(wxIsalnum(ch) || ch == '-' || ch == '.' || ch == '_'))
				return false;
		}
		return true;
	}

	bool IsValidEndpoint(const wxString& addr, bool requirePort)
	{
		const wxString s = TrimCopy(addr);
		if (s.IsEmpty() || s.Contains(wxS("://")))
			return false;

		wxString host = s;
		wxString port;

		if (s.StartsWith(wxS("[")))
		{
			// Bracketed IPv6: [::1] or [::1]:8080
			const int closeBracket = s.Find(']');
			if (closeBracket == wxNOT_FOUND || closeBracket <= 1)
				return false;

			host = s.Mid(1, static_cast<size_t>(closeBracket - 1));
			const wxString rest = s.Mid(static_cast<size_t>(closeBracket + 1));
			if (!rest.IsEmpty())
			{
				if (!rest.StartsWith(wxS(":")))
					return false;
				port = rest.Mid(1);
				if (!IsValidPort(port))
					return false;
			}
			else if (requirePort)
			{
				return false;
			}

			// Basic IPv6 char check
			for (size_t i = 0; i < host.Length(); ++i)
			{
				const wxUniChar ch = host[i];
				if (!(wxIsxdigit(ch) || ch == ':'))
					return false;
			}
			return host.Contains(wxS(":"));
		}

		const int firstColon = s.Find(':');
		const int lastColon = s.Find(':', true);
		if (firstColon != wxNOT_FOUND)
		{
			if (firstColon != lastColon)
			{
				// Unbracketed IPv6 literal (no port possible)
				if (requirePort)
					return false;
				for (size_t i = 0; i < s.Length(); ++i)
				{
					const wxUniChar ch = s[i];
					if (!(wxIsxdigit(ch) || ch == ':'))
						return false;
				}
				return true;
			}

			host = s.Left(static_cast<size_t>(firstColon));
			port = s.Mid(static_cast<size_t>(firstColon + 1));
			if (!IsValidPort(port))
				return false;
		}
		else if (requirePort)
		{
			return false;
		}

		return IsValidHostOrIp(host);
	}

	bool ValidateUrl(const wxString& url, bool requirePort)
	{
		const wxString s = TrimCopy(url);
		if (!s.Contains(wxS("://")))
			return false;

		wxURI uri(s);
		if (!uri.HasScheme() || !uri.HasServer())
			return false;

		if (requirePort && !uri.HasPort())
			return false;

		if (uri.HasPort() && !IsValidPort(uri.GetPort()))
			return false;

		return !uri.GetServer().IsEmpty();
	}

	bool ParseDate(const wxString& str, wxDateTime* out)
	{
		const wxString s = TrimCopy(str);
		if (s.IsEmpty())
			return false;

		wxDateTime dt;
		if (dt.ParseISODate(s) || dt.ParseDate(s))
		{
			if (out)
				*out = dt;
			return true;
		}
		return false;
	}

	wxString ExpandHexValuesInString(const wxString& json)
	{
		const std::string utf8 = ToUtf8(json);
		std::string out;
		out.reserve(utf8.size());

		bool inString = false;
		bool escaped = false;

		for (size_t i = 0; i < utf8.size(); )
		{
			const char c = utf8[i];

			if (inString)
			{
				out.push_back(c);
				if (escaped)
					escaped = false;
				else if (c == '\\')
					escaped = true;
				else if (c == '"')
					inString = false;
				++i;
				continue;
			}

			if (c == '"')
			{
				inString = true;
				out.push_back(c);
				++i;
				continue;
			}

			if (c == '0' && i + 2 < utf8.size() && (utf8[i + 1] == 'x' || utf8[i + 1] == 'X') &&
				std::isxdigit(static_cast<unsigned char>(utf8[i + 2])))
			{
				const bool prevDelim = (i == 0) ||
					(!std::isalnum(static_cast<unsigned char>(utf8[i - 1])) && utf8[i - 1] != '_');

				if (prevDelim)
				{
					size_t j = i + 2;
					while (j < utf8.size() && std::isxdigit(static_cast<unsigned char>(utf8[j])))
						++j;

					const std::string hexToken = utf8.substr(i + 2, j - (i + 2));
					try
					{
						const unsigned long long val = std::stoull(hexToken, nullptr, 16);
						out.append(std::to_string(val));
						i = j;
						continue;
					}
					catch (...)
					{
						// Fallback: emit verbatim if overflow
					}
				}
			}

			out.push_back(c);
			++i;
		}

		return FromUtf8(out);
	}

	bool ParseJson(const wxString& json, Json::Value& out, wxString* err)
	{
		const std::string s = ToUtf8(json);
		Json::CharReaderBuilder builder;
		builder["collectComments"] = false;
		JSONCPP_STRING parseErr;

		const std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
		if (!reader->parse(s.data(), s.data() + s.size(), &out, &parseErr))
		{
			if (err)
				*err = FromUtf8(parseErr);
			return false;
		}

		return true;
	}

	bool ValidateJsonString(const wxString& json, wxString* err)
	{
		Json::Value root;
		return ParseJson(json, root, err);
	}

	bool ValidateAndFormatJsonString(wxString* json, wxString* err)
	{
		if (!json)
			return false;

		Json::Value root;
		if (!ParseJson(*json, root, err))
			return false;

		*json = JsonToString(root, true);
		return true;
	}

	wxString JsonToString(const Json::Value& root, bool styled)
	{
		Json::StreamWriterBuilder builder;
		if (!styled)
			builder["indentation"] = "";
		else
			builder["indentation"] = "  ";

		return FromUtf8(Json::writeString(builder, root));
	}
}
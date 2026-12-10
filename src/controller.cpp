/*-----------------------------------------------------------------------------
 | Title:       controller.cpp
 | Purpose:     Implementation of DataEntryController and built-in validators.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/controller.h"
#include "wxjde/dataentry.h"
#include "wxjde/propfactory.h"
#include "internal/utils.h"

#include <cmath>
#include <wx/datetime.h>
#include <wx/longlong.h>
#include <wx/propgrid/property.h>
#include <wx/propgrid/propgrid.h>

namespace wxJDE
{
	namespace
	{
		wxString CleanPromptLabel(const DataEntryItem& item)
		{
			wxString label(item.Prompt);
			label.Trim(true).Trim(false);
			if (label.EndsWith(wxS(":")))
				label.RemoveLast();
			label.Trim(true);
			if (label.EndsWith(wxS(" *")))
				label.RemoveLast(2);
			else if (label.EndsWith(wxS("*")))
				label.RemoveLast();
			label.Trim(true);
			return label.IsEmpty() ? item.Name : label;
		}

		bool IsVariantEmptyForItem(const DataEntryItem& item, const wxVariant& val)
		{
			if (val.IsNull())
				return true;

			switch (item.Type)
			{
				case ItemType::Choice:
				case ItemType::ChoiceIndex:
				case ItemType::Enum:
					if (val.IsType(wxS("long")) || val.IsType(wxS("longlong")))
						return val.GetLong() < 0;
					return detail::TrimCopy(val.GetString()).IsEmpty();

				case ItemType::MultiChoice:
					if (val.IsType(wxS("arrstring")))
						return val.GetArrayString().IsEmpty();
					return detail::TrimCopy(val.GetString()).IsEmpty();

				case ItemType::Date:
					if (val.IsType(wxS("datetime")))
						return !val.GetDateTime().IsValid();
					return detail::TrimCopy(val.GetString()).IsEmpty();

				case ItemType::Password:
					return val.GetString().IsEmpty();

				default:
					return detail::TrimCopy(val.GetString()).IsEmpty();
			}
		}

		bool TryGetInt64(const wxVariant& v, wxLongLong_t& out)
		{
			if (v.IsType(wxS("longlong")))
			{
				out = v.GetLongLong().GetValue();
				return true;
			}
			if (v.IsType(wxS("ulonglong")))
			{
				out = static_cast<wxLongLong_t>(v.GetULongLong().GetValue());
				return true;
			}
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
			{
				out = v.GetLong();
				return true;
			}
			if (v.IsType(wxS("double")))
			{
				out = static_cast<wxLongLong_t>(v.GetDouble());
				return true;
			}
			return detail::TrimCopy(v.GetString()).ToLongLong(&out);
		}

		bool TryGetUInt64(const wxVariant& v, wxULongLong_t& out)
		{
			if (v.IsType(wxS("ulonglong")))
			{
				out = v.GetULongLong().GetValue();
				return true;
			}
			if (v.IsType(wxS("longlong")))
			{
				const wxLongLong_t signedVal = v.GetLongLong().GetValue();
				if (signedVal < 0)
					return false;
				out = static_cast<wxULongLong_t>(signedVal);
				return true;
			}
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
			{
				const long signedVal = v.GetLong();
				if (signedVal < 0)
					return false;
				out = static_cast<wxULongLong_t>(signedVal);
				return true;
			}
			if (v.IsType(wxS("double")))
			{
				const double d = v.GetDouble();
				if (!std::isfinite(d) || d < 0.0)
					return false;
				out = static_cast<wxULongLong_t>(d);
				return true;
			}
			const wxString s = detail::TrimCopy(v.GetString());
			if (s.StartsWith(wxS("-")))
				return false;
			return s.ToULongLong(&out);
		}

		bool TryGetDouble(const wxVariant& v, double& out)
		{
			if (v.IsType(wxS("double")))
			{
				out = v.GetDouble();
				return std::isfinite(out);
			}
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
			{
				out = static_cast<double>(v.GetLong());
				return true;
			}
			if (v.IsType(wxS("longlong")))
			{
				out = static_cast<double>(v.GetLongLong().GetValue());
				return true;
			}
			if (v.IsType(wxS("ulonglong")))
			{
				out = static_cast<double>(v.GetULongLong().GetValue());
				return true;
			}
			return detail::TrimCopy(v.GetString()).ToCDouble(&out) && std::isfinite(out);
		}
	}

	DataEntryController::DataEntryController() = default;

	bool DataEntryController::ValidateItem(const DataEntryItem& item, const wxVariant& optValue) const
	{
		wxString err;
		const bool ok = ItemValidation(item, optValue, &err);
		if (!ok && !err.IsEmpty())
			SetValidationError(err);
		return ok;
	}

	bool DataEntryController::ItemValidation(const DataEntryItem& item,
		const wxVariant& optValue, wxString* errMsg)
	{
		auto setErr = [errMsg](const wxString& msg)
		{
			if (errMsg)
				*errMsg = msg;
		};

		if (item.Property && (!item.Property->IsEnabled() || item.Readonly))
			return true;

		const wxString label = CleanPromptLabel(item);
		const bool isEmpty = IsVariantEmptyForItem(item, optValue);

		if (item.Required && isEmpty)
		{
			setErr(wxString::Format(_("%s: this property cannot be blank."), label));
			return false;
		}

		if (isEmpty)
			return true;

		switch (item.Type)
		{
			case ItemType::Void:
			case ItemType::Bool:
			case ItemType::Choice:
			case ItemType::ChoiceIndex:
			case ItemType::Enum:
			case ItemType::Flags:
			case ItemType::MultiChoice:
			case ItemType::Category:
			case ItemType::String:
			case ItemType::LongString:
			case ItemType::Label:
			case ItemType::Password:
			default:
				break;

			case ItemType::Custom:
			{
				if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(item.TypeName))
				{
					if (handler->onValidate)
						return handler->onValidate(item, optValue, errMsg);
				}
				break;
			}

			case ItemType::Int:
			{
				wxLongLong_t val = 0;
				if (!TryGetInt64(optValue, val))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid integer value."),
						label, optValue.GetString()));
					return false;
				}

				wxLongLong_t minV = 0, maxV = 0;
				const bool hasMin = !item.Min.IsNull() && TryGetInt64(item.Min, minV);
				const bool hasMax = !item.Max.IsNull() && TryGetInt64(item.Max, maxV);

				if ((hasMin && val < minV) || (hasMax && val > maxV))
				{
					const wxString minS = wxLongLong(minV).ToString();
					const wxString maxS = wxLongLong(maxV).ToString();
					if (hasMin && hasMax)
						setErr(wxString::Format(_("%s: value must be between %s and %s."), label, minS, maxS));
					else if (hasMin)
						setErr(wxString::Format(_("%s: value must be >= %s."), label, minS));
					else
						setErr(wxString::Format(_("%s: value must be <= %s."), label, maxS));
					return false;
				}
				break;
			}

			case ItemType::UInt:
			{
				wxULongLong_t val = 0;
				if (!TryGetUInt64(optValue, val))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid unsigned integer value."),
						label, optValue.GetString()));
					return false;
				}

				wxULongLong_t minV = 0, maxV = 0;
				const bool hasMin = !item.Min.IsNull() && TryGetUInt64(item.Min, minV);
				const bool hasMax = !item.Max.IsNull() && TryGetUInt64(item.Max, maxV);

				if ((hasMin && val < minV) || (hasMax && val > maxV))
				{
					const wxString minS = wxULongLong(minV).ToString();
					const wxString maxS = wxULongLong(maxV).ToString();
					if (hasMin && hasMax)
						setErr(wxString::Format(_("%s: value must be between %s and %s."), label, minS, maxS));
					else if (hasMin)
						setErr(wxString::Format(_("%s: value must be >= %s."), label, minS));
					else
						setErr(wxString::Format(_("%s: value must be <= %s."), label, maxS));
					return false;
				}
				break;
			}

			case ItemType::Float:
			{
				double val = 0.0;
				if (!TryGetDouble(optValue, val))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid floating-point value."),
						label, optValue.GetString()));
					return false;
				}

				double minV = 0.0, maxV = 0.0;
				const bool hasMin = !item.Min.IsNull() && TryGetDouble(item.Min, minV);
				const bool hasMax = !item.Max.IsNull() && TryGetDouble(item.Max, maxV);

				if ((hasMin && val < minV) || (hasMax && val > maxV))
				{
					if (hasMin && hasMax)
						setErr(wxString::Format(_("%s: value must be between %g and %g."), label, minV, maxV));
					else if (hasMin)
						setErr(wxString::Format(_("%s: value must be >= %g."), label, minV));
					else
						setErr(wxString::Format(_("%s: value must be <= %g."), label, maxV));
					return false;
				}
				break;
			}

			case ItemType::Hex:
			{
				wxString hexStr = detail::TrimCopy(optValue.GetString());
				if (hexStr.StartsWith(wxS("0x")) || hexStr.StartsWith(wxS("0X")))
					hexStr = hexStr.Mid(2);

				wxULongLong_t val = 0;
				if (hexStr.IsEmpty() || !hexStr.ToULongLong(&val, 16))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid hexadecimal value."),
						label, optValue.GetString()));
					return false;
				}

				wxULongLong_t minV = 0, maxV = 0;
				const bool hasMin = !item.Min.IsNull() && TryGetUInt64(item.Min, minV);
				const bool hasMax = !item.Max.IsNull() && TryGetUInt64(item.Max, maxV);

				if ((hasMin && val < minV) || (hasMax && val > maxV))
				{
					const wxString minHex = wxString::Format(wxS("0x%llX"), static_cast<unsigned long long>(minV));
					const wxString maxHex = wxString::Format(wxS("0x%llX"), static_cast<unsigned long long>(maxV));
					if (hasMin && hasMax)
						setErr(wxString::Format(_("%s: value must be between %s and %s."), label, minHex, maxHex));
					else if (hasMin)
						setErr(wxString::Format(_("%s: value must be >= %s."), label, minHex));
					else
						setErr(wxString::Format(_("%s: value must be <= %s."), label, maxHex));
					return false;
				}
				break;
			}

			case ItemType::Date:
			{
				if (optValue.IsType(wxS("datetime")))
				{
					if (!optValue.GetDateTime().IsValid())
					{
						setErr(wxString::Format(_("%s: invalid date."), label));
						return false;
					}
				}
				else if (!detail::ParseDate(optValue.GetString()))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid date."),
						label, optValue.GetString()));
					return false;
				}
				break;
			}

			case ItemType::FileFullPath:
			case ItemType::File:
			case ItemType::Dir:
				if (!detail::ValidatePath(optValue.GetString()))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid path."),
						label, optValue.GetString()));
					return false;
				}
				break;

			case ItemType::Mail:
				if (!detail::ValidateEmail(optValue.GetString()))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid email address."),
						label, optValue.GetString()));
					return false;
				}
				break;

			case ItemType::NetAddrPort:
				if (!detail::IsValidEndpoint(optValue.GetString(), true) &&
					!detail::ValidateUrl(optValue.GetString(), true))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid network address (host:port) or URL."),
						label, optValue.GetString()));
					return false;
				}
				break;

			case ItemType::NetAddr:
				if (!detail::IsValidEndpoint(optValue.GetString()) &&
					!detail::ValidateUrl(optValue.GetString()))
				{
					setErr(wxString::Format(_("%s: '%s' is not a valid network address or URL."),
						label, optValue.GetString()));
					return false;
				}
				break;
		}

		return true;
	}

	void DataEntryController::OnPropertyChanging(wxPropertyGridEvent& event)
	{
		wxPGProperty* p = event.GetProperty();
		if (!p)
		{
			event.Skip();
			return;
		}

		auto* item = static_cast<DataEntryItem*>(p->GetClientData());
		if (!item)
		{
			event.Skip();
			return;
		}

		ClearValidationError();
		if (!ValidateItem(*item, event.GetPropertyValue()))
		{
			if (!m_lastValidationError.IsEmpty())
				event.SetValidationFailureMessage(m_lastValidationError);
			event.Veto();
		}
		else
		{
			event.Skip();
		}
	}

	void DataEntryController::OnPropertyChanged(wxPropertyGridEvent& event)
	{
		wxPGProperty* p = event.GetProperty();
		if (!p)
		{
			event.Skip();
			return;
		}

		auto* item = static_cast<DataEntryItem*>(p->GetClientData());
		if (!item)
		{
			event.Skip();
			return;
		}

		OnItemUpdated(*item, event.GetPropertyValue());
		event.Skip();
	}
}

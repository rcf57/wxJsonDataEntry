/*-----------------------------------------------------------------------------
 | Title:       dataentry.cpp
 | Purpose:     Core data entry model, panel, and dialog implementation.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/dataentry.h"
#include "wxjde/jsonsetdef.h"
#include "wxjde/macroregistry.h"
#include "wxjde/hyperlink_prop.h"
#include "internal/disableif.h"
#include "internal/utils.h"

#include <wx/button.h>
#include <wx/datetime.h>
#include <wx/filedlg.h>
#include <wx/log.h>
#include <wx/longlong.h>
#include <wx/msgdlg.h>
#include <wx/persist.h>
#include <wx/persist/toplevel.h>
#include <wx/propgrid/advprops.h>
#include <wx/propgrid/editors.h>
#include <wx/propgrid/manager.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statline.h>
#include <wx/stattext.h>
#include <wx/treectrl.h>
#include <wx/valtext.h>
#include <json/json.h>

namespace wxJDE
{
	namespace
	{
		enum MyIDs
		{
			myID_PROP_MANAGER = wxID_HIGHEST + 1,
			myID_TREE_BOOK
		};

		// JSON schema keywords
		constexpr const char* sk_settings     = "settings";
		constexpr const char* sk_properties   = "properties";
		constexpr const char* sk_name         = "name";
		constexpr const char* sk_title        = "title";
		constexpr const char* sk_help         = "help";
		constexpr const char* sk_type         = "type";
		constexpr const char* sk_prompt       = "prompt";
		constexpr const char* sk_default      = "default";
		constexpr const char* sk_um           = "um";
		constexpr const char* sk_min          = "min";
		constexpr const char* sk_max          = "max";
		constexpr const char* sk_precision    = "precision";
		constexpr const char* sk_items        = "items";
		constexpr const char* sk_required     = "required";
		constexpr const char* sk_disable_if   = "disable_if";
		constexpr const char* sk_readonly     = "read-only";
		constexpr const char* sk_file_wildcard = "file_wildcard";
		constexpr const char* sk_target       = "target";
		constexpr const char* sk_caption      = "caption";

		void ApplyPropertyReadOnlyStyle(wxPGProperty* property, bool ro)
		{
			if (!property || !property->GetGrid())
				return;

			property->GetGrid()->SetPropertyReadOnly(property, ro);

			if (ro)
			{
				const wxColour winCol = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
				const wxColour btnCol = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
				const wxColour roBg(
					(winCol.Red() + btnCol.Red()) / 2,
					(winCol.Green() + btnCol.Green()) / 2,
					(winCol.Blue() + btnCol.Blue()) / 2);

				property->GetCell(1).SetBgCol(roBg);
				property->GetCell(1).SetFgCol(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
			}
			else
			{
				property->GetCell(1).SetBgCol(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
				property->GetCell(1).SetFgCol(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
			}
		}

		wxString JsonScalarToWxString(const Json::Value& v)
		{
			if (v.isNull())
				return wxEmptyString;
			if (v.isString())
				return detail::FromUtf8(v.asString());
			if (v.isBool())
				return v.asBool() ? wxS("true") : wxS("false");
			if (v.isInt64())
				return wxLongLong(v.asInt64()).ToString();
			if (v.isUInt64())
				return wxULongLong(v.asUInt64()).ToString();
			if (v.isNumeric())
				return wxString::FromCDouble(v.asDouble());
			return wxEmptyString;
		}

		bool ParseUInt64FromJson(const Json::Value& v, wxULongLong_t& out)
		{
			if (v.isNull())
				return false;
			if (v.isString())
			{
				const wxString s = detail::NormalizeString(v.asString());
				return s.ToULongLong(&out, 0);
			}
			if (v.isUInt64())
			{
				out = v.asUInt64();
				return true;
			}
			if (v.isInt64() && v.asInt64() >= 0)
			{
				out = static_cast<wxULongLong_t>(v.asInt64());
				return true;
			}
			if (v.isNumeric() && v.asDouble() >= 0.0)
			{
				out = static_cast<wxULongLong_t>(v.asDouble());
				return true;
			}
			return false;
		}

		long VariantToLong(const wxVariant& v, long fallback = 0)
		{
			if (v.IsNull())
				return fallback;
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
				return v.GetLong();
			if (v.IsType(wxS("longlong")))
				return static_cast<long>(v.GetLongLong().GetValue());
			if (v.IsType(wxS("ulonglong")))
				return static_cast<long>(v.GetULongLong().GetValue());
			if (v.IsType(wxS("double")))
				return static_cast<long>(v.GetDouble());
			long out = fallback;
			v.GetString().ToLong(&out);
			return out;
		}

		wxULongLong_t VariantToULongLong(const wxVariant& v, wxULongLong_t fallback = 0)
		{
			if (v.IsNull())
				return fallback;
			if (v.IsType(wxS("ulonglong")))
				return v.GetULongLong().GetValue();
			if (v.IsType(wxS("longlong")))
			{
				const wxLongLong_t s = v.GetLongLong().GetValue();
				return s >= 0 ? static_cast<wxULongLong_t>(s) : fallback;
			}
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
			{
				const long s = v.GetLong();
				return s >= 0 ? static_cast<wxULongLong_t>(s) : fallback;
			}
			if (v.IsType(wxS("double")))
			{
				const double d = v.GetDouble();
				return d >= 0.0 ? static_cast<wxULongLong_t>(d) : fallback;
			}
			wxULongLong_t out = fallback;
			detail::TrimCopy(v.GetString()).ToULongLong(&out, 0);
			return out;
		}

		wxLongLong_t VariantToLongLong(const wxVariant& v, wxLongLong_t fallback = 0)
		{
			if (v.IsNull())
				return fallback;
			if (v.IsType(wxS("longlong")))
				return v.GetLongLong().GetValue();
			if (v.IsType(wxS("ulonglong")))
				return static_cast<wxLongLong_t>(v.GetULongLong().GetValue());
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
				return v.GetLong();
			if (v.IsType(wxS("double")))
				return static_cast<wxLongLong_t>(v.GetDouble());
			wxLongLong_t out = fallback;
			detail::TrimCopy(v.GetString()).ToLongLong(&out, 0);
			return out;
		}

		double VariantToDouble(const wxVariant& v, double fallback = 0.0)
		{
			if (v.IsNull())
				return fallback;
			if (v.IsType(wxS("double")))
				return v.GetDouble();
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
				return static_cast<double>(v.GetLong());
			if (v.IsType(wxS("longlong")))
				return static_cast<double>(v.GetLongLong().GetValue());
			if (v.IsType(wxS("ulonglong")))
				return static_cast<double>(v.GetULongLong().GetValue());
			double out = fallback;
			detail::TrimCopy(v.GetString()).ToCDouble(&out);
			return out;
		}

		DataEntryPage CreatePage(IItemManager* itemManager, const Json::Value& root)
		{
			wxASSERT(itemManager != nullptr);

			const wxString settingsName = detail::FromUtf8(root[sk_name].asString());
			const wxString settingsTitle = detail::FromUtf8(root[sk_title].asString());
			wxString settingsHelp;
			if (!root[sk_help].isNull())
				settingsHelp = detail::FromUtf8(root[sk_help].asString());

			const Json::Value& properties = root[sk_properties];
			if (!properties.isArray())
				return DataEntryPage();

			DataEntryItems items;
			void* userCtx = itemManager->GetUserContext();
			const auto& registry = PropertyTypeRegistry::Get();

			for (const auto& propJson : properties)
			{
				const wxString rawTypeName = detail::NormalizeString(propJson[sk_type].asString());
				const wxString normTypeName = PropertyTypeRegistry::NormalizeTypeName(rawTypeName);
				const ItemType type = registry.ResolveType(normTypeName);

				if (type == ItemType::Unknown)
				{
					wxMessageBox(
						wxString::Format(_("The property type (%s) of '%s' is unknown."),
							rawTypeName, settingsName),
						settingsHelp.IsEmpty() ? detail::GetAppTitleFallback() : settingsHelp,
						wxICON_WARNING);
					return DataEntryPage();
				}

				const bool required = !propJson[sk_required].isNull() &&
					(propJson[sk_required].isBool()
						? propJson[sk_required].asBool()
						: detail::ToBool(JsonScalarToWxString(propJson[sk_required])));

				wxString prompt = detail::NormalizeString(propJson[sk_prompt].asString());
				if (!prompt.IsEmpty() && type != ItemType::Category)
				{
					prompt.Trim(true);
					if (prompt.Last() == ':')
						prompt.RemoveLast();

					if (required)
						prompt << wxS(" *");

					prompt << wxS(": ");
				}

				wxString defaultStr;
				if (!propJson[sk_target].isNull())
					defaultStr = detail::NormalizeString(JsonScalarToWxString(propJson[sk_target]));
				else if (!propJson[sk_default].isNull())
					defaultStr = detail::NormalizeString(JsonScalarToWxString(propJson[sk_default]));

				if (!defaultStr.IsEmpty())
					defaultStr = MacroRegistry::Get().Expand(defaultStr, userCtx);

				wxString help;
				if (!propJson[sk_help].isNull())
					help = detail::NormalizeString(propJson[sk_help].asString());

				DataEntryItem item(
					detail::NormalizeString(propJson[sk_name].asString()),
					type,
					normTypeName,
					defaultStr,
					prompt,
					help,
					required);

				if (!propJson[sk_um].isNull())
					item.Um = detail::NormalizeString(propJson[sk_um].asString());

				if (!propJson[sk_disable_if].isNull())
					item.DisableCondition = detail::NormalizeString(propJson[sk_disable_if].asString());

				if (!propJson[sk_file_wildcard].isNull())
					item.FileWildcard = detail::NormalizeString(propJson[sk_file_wildcard].asString());
				
				if (!propJson[sk_caption].isNull() && item.Type == ItemType::Hyperlink)
					item.Caption = detail::NormalizeString(propJson[sk_caption].asString());

				if (!propJson[sk_precision].isNull() && propJson[sk_precision].isUInt())
					item.Precision = static_cast<long>(propJson[sk_precision].asUInt());

				if (!propJson[sk_readonly].isNull())
				{
					item.Readonly = propJson[sk_readonly].isBool()
						? propJson[sk_readonly].asBool()
						: detail::ToBool(JsonScalarToWxString(propJson[sk_readonly]));
				}

				if (item.IsNumber())
				{
					if (item.IsFloat())
					{
						if (!propJson[sk_min].isNull() && propJson[sk_min].isNumeric())
							item.Min = propJson[sk_min].asDouble();
						if (!propJson[sk_max].isNull() && propJson[sk_max].isNumeric())
							item.Max = propJson[sk_max].asDouble();
					}
					else if (item.Type == ItemType::UInt || item.Type == ItemType::Hex)
					{
						wxULongLong_t v = 0;
						if (ParseUInt64FromJson(propJson[sk_min], v))
							item.Min = wxULongLong(v);
						if (ParseUInt64FromJson(propJson[sk_max], v))
							item.Max = wxULongLong(v);
					}
					else
					{
						if (!propJson[sk_min].isNull() && propJson[sk_min].isInt64())
							item.Min = wxLongLong(static_cast<wxLongLong_t>(propJson[sk_min].asInt64()));
						if (!propJson[sk_max].isNull() && propJson[sk_max].isInt64())
							item.Max = wxLongLong(static_cast<wxLongLong_t>(propJson[sk_max].asInt64()));
					}
				}
				else if (item.IsOptions())
				{
					if (!propJson[sk_items].isNull() && propJson[sk_items].isString())
					{
						const wxString rawItems = detail::FromUtf8(propJson[sk_items].asString());
						const wxString expandedItems = MacroRegistry::Get().Expand(rawItems, userCtx);
						detail::Split(item.Items, expandedItems, wxS("|"));
					}
				}
				else if (item.IsString())
				{
					if (!propJson[sk_max].isNull() && propJson[sk_max].isNumeric())
					{
						const long maxLen = static_cast<long>(propJson[sk_max].asDouble());
						item.Max = maxLen;
						if (maxLen >= 0)
							item.DefaultValue = item.DefaultValue.GetString().Left(static_cast<size_t>(maxLen));
					}
				}				items.push_back(std::move(item));
			}

			if (!items.empty())
				return DataEntryPage(itemManager, settingsName, settingsTitle, settingsHelp, items);

			return DataEntryPage();
		}

		DataEntryPages* CreatePropertiesPages(IItemManager* itemManager, const wxString& settingsDefinition)
		{
			Json::Value root;
			wxString err;
			if (!detail::ParseJson(settingsDefinition, root, &err))
			{
				wxMessageBox(
					wxString::Format(wxS("%s\n%s"), err, settingsDefinition),
					detail::GetAppTitleFallback(), wxICON_WARNING);
				return nullptr;
			}

			root = root[sk_settings];
			if (root.isNull() || (!root.isArray() && !root.isObject()))
			{
				wxMessageBox(
					wxString::Format(
						_("JSON settings not well defined. It should contain a \"%s\" array or object.\n%s"),
						sk_settings, settingsDefinition),
					detail::GetAppTitleFallback(), wxICON_WARNING);
				return nullptr;
			}

			auto pages = std::make_unique<DataEntryPages>();

			if (root.isObject())
			{
				DataEntryPage page = CreatePage(itemManager, root);
				if (page.IsOk())
					pages->push_back(std::move(page));
			}
			else
			{
				for (const auto& entry : root)
				{
					DataEntryPage page = CreatePage(itemManager, entry);
					if (page.IsOk())
						pages->push_back(std::move(page));
				}
			}

			if (!pages->empty())
				return pages.release();

			return nullptr;
		}

		wxString MergeSettings(const wxArrayString& definitions, wxArrayInt* pageCount = nullptr)
		{
			Json::Value root;

			for (const auto& defStr : definitions)
			{
				Json::Value item;
				wxString err;
				if (!detail::ParseJson(defStr, item, &err))
				{
					wxMessageBox(
						wxString::Format(wxS("%s\n%s"), err, defStr),
						detail::GetAppTitleFallback(), wxICON_WARNING);
					return wxEmptyString;
				}

				item = item[sk_settings];
				if (item.isNull() || (!item.isObject() && !item.isArray()))
				{
					wxMessageBox(
						wxString::Format(
							_("JSON settings not well defined. It should contain a \"%s\" array or object.\n%s"),
							sk_settings, defStr),
						detail::GetAppTitleFallback(), wxICON_WARNING);
					return wxEmptyString;
				}

				if (item.isArray())
				{
					if (pageCount)
						pageCount->Add(static_cast<int>(item.size()));
					for (const auto& entry : item)
						root[sk_settings].append(entry);
				}
				else
				{
					root[sk_settings].append(item);
					if (pageCount)
						pageCount->Add(1);
				}
			}

			return detail::JsonToString(root);
		}

		void AddPropertyToGrid(wxPropertyGridPage* grid, wxPGProperty* category,
			wxPGProperty* property, DataEntryItem& item)
		{
			item.Property = property;
			if (!property)
				return;

			if (category)
				property = grid->AppendIn(category, property);
			else
				property = grid->Append(property);

			if (!item.Um.IsEmpty())
				property->SetAttribute(wxPG_ATTR_UNITS, item.Um);

			if (!item.Max.IsNull() && item.IsString())
				property->SetMaxLength(VariantToLong(item.Max));

			if (!item.Precision.IsNull())
				property->SetAttribute(wxPG_FLOAT_PRECISION, item.Precision);

			property->SetClientData(&item);

			wxString help = item.Help;
			wxArrayString meta;

			if (item.Type != ItemType::Password && item.Type != ItemType::Hyperlink && !item.DefaultValue.IsNull())
			{
				wxString defStr = item.DefaultValue.GetString();
				if (!defStr.IsEmpty())
				{
					if (!item.Um.IsEmpty())
						defStr << wxS(" ") << item.Um;
					meta.Add(wxString::Format(_("Default: %s"), defStr));
				}
			}

			if (item.IsNumber() && (!item.Min.IsNull() || !item.Max.IsNull()))
			{
				const wxString minStr = item.Min.IsNull() ? wxString(wxS("-inf")) : item.Min.GetString();
				const wxString maxStr = item.Max.IsNull() ? wxString(wxS("+inf")) : item.Max.GetString();
				meta.Add(wxString::Format(_("Range: [%s .. %s]"), minStr, maxStr));
			}
			else if (item.IsString() && !item.Max.IsNull())
			{
				meta.Add(wxString::Format(_("Max length: %ld"), VariantToLong(item.Max)));
			}

			if (item.Readonly)
				meta.Add(_("Read-only"));
			else if (item.Required)
				meta.Add(_("Required"));

			if (!meta.IsEmpty())
			{
				wxString metaLine = wxJoin(meta, '|', '\0');
				
				metaLine.Replace(wxS("|"), wxS("  |  "));

				if (!help.IsEmpty())
					help << wxS("\n") << metaLine;
				else
					help = metaLine;
			}

			property->SetHelpString(help);

			if (item.Readonly)
				ApplyPropertyReadOnlyStyle(property, true);
		}

		void PopulateGridWithItems(wxPropertyGridPage* propGrid, DataEntryPage& page, IItemManager* itemManager)
		{
			wxPGProperty* category = nullptr;

			for (size_t i = 0; i < page.Items.size(); ++i)
			{
				DataEntryItem& iit = page.Items[i];
				wxPGProperty* property = nullptr;
				const wxString fullName = page.Name + wxS("/") + iit.Name;

				switch (iit.Type)
				{
					case ItemType::Bool:
					{
						if (iit.DefaultValue.IsNull() || iit.DefaultValue.GetString().IsEmpty())
							iit.DefaultValue = false;
						else if (iit.DefaultValue.IsType(wxS("string")))
							iit.DefaultValue = detail::ToBool(iit.DefaultValue.GetString());

						property = new wxBoolProperty(iit.Prompt, fullName, iit.DefaultValue.GetBool());
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::Date:
					{
						wxDateTime dt;
						if (!detail::ParseDate(iit.DefaultValue.GetString(), &dt))
							dt = wxInvalidDateTime;

						property = new wxDateProperty(iit.Prompt, fullName, dt);
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::Dir:
					{
						property = new wxDirProperty(iit.Prompt, fullName, iit.DefaultValue.GetString());
						AddPropertyToGrid(propGrid, category, property, iit);
						property->SetAttribute(wxPG_DIALOG_TITLE, iit.Help);
						break;
					}

					case ItemType::Choice:
					case ItemType::ChoiceIndex:
					case ItemType::Enum:
					{
						property = new wxEnumProperty(iit.Prompt, fullName, iit.Items);
						AddPropertyToGrid(propGrid, category, property, iit);

						const wxString defVal = iit.DefaultValue.GetString();
						if (!defVal.IsEmpty())
						{
							const int idx = iit.Items.Index(defVal, false);

							if (idx != wxNOT_FOUND)
							{
								property->SetValue(static_cast<long>(idx));
							}
							else
							{
								long numIdx = -1;
								if (defVal.ToLong(&numIdx) && numIdx >= 0 &&
									numIdx < static_cast<long>(iit.Items.size()))
								{
									property->SetValue(numIdx);
								}
								else
								{
									property->SetValueToUnspecified();
								}
							}
						}
						else
						{
							property->SetValueToUnspecified();
						}
						break;
					}

					case ItemType::Flags:
					{
						wxPGChoices choices;
						for (size_t bit = 0; bit < iit.Items.size() && bit < 31; ++bit)
							choices.Add(iit.Items[bit], 1 << bit);

						long defFlags = 0;
						if (!iit.DefaultValue.GetString().IsEmpty())
							iit.DefaultValue.GetString().ToLong(&defFlags, 0);

						property = new wxFlagsProperty(iit.Prompt, fullName, choices, defFlags);
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::File:
					{
						property = new wxFileProperty(iit.Prompt, fullName, iit.DefaultValue.GetString());
						AddPropertyToGrid(propGrid, category, property, iit);
						if (!iit.FileWildcard.IsEmpty())
							property->SetAttribute(wxPG_FILE_WILDCARD, iit.FileWildcard);
						property->SetAttribute(wxPG_DIALOG_TITLE, iit.Help);
						break;
					}

					case ItemType::FileFullPath:
					{
						property = new wxFileProperty(iit.Prompt, fullName, iit.DefaultValue.GetString());
						AddPropertyToGrid(propGrid, category, property, iit);
						if (!iit.FileWildcard.IsEmpty())
							property->SetAttribute(wxPG_FILE_WILDCARD, iit.FileWildcard);
						property->SetAttribute(wxPG_FILE_SHOW_FULL_PATH, true);
						property->SetAttribute(wxPG_DIALOG_TITLE, iit.Help);
						break;
					}

					case ItemType::Float:
					{
						const double defVal = VariantToDouble(iit.DefaultValue, 0.0);
						property = new wxFloatProperty(iit.Prompt, fullName, defVal);
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::Int:
					{
						const long defVal = VariantToLong(iit.DefaultValue, 0);
						property = new wxIntProperty(iit.Prompt, fullName, defVal);
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::UInt:
					{
						const wxULongLong_t defVal = VariantToULongLong(iit.DefaultValue, 0);
						property = new wxUIntProperty(iit.Prompt, fullName, wxULongLong(defVal));
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::Hex:
					{
						property = new wxStringProperty(iit.Prompt, fullName, iit.DefaultValue.GetString());
						AddPropertyToGrid(propGrid, category, property, iit);
						wxTextValidator textValidator(wxFILTER_XDIGITS);
						property->SetValidator(textValidator);
						property->SetMaxLength(8);
						break;
					}

					case ItemType::LongString:
					{
						property = new wxLongStringProperty(iit.Prompt, fullName, iit.DefaultValue.GetString());
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::MultiChoice:
					{
						wxArrayString choicesValues;
						detail::Split(choicesValues, iit.DefaultValue.GetString(), wxS(" ;,|"), true, true);
						property = new wxMultiChoiceProperty(iit.Prompt, fullName, iit.Items, choicesValues);
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::Category:
					{
						auto* cat = new wxPropertyCategory(iit.Prompt, fullName);
						category = propGrid->Append(cat);
						category->SetHelpString(iit.Help);
						break;
					}

					case ItemType::Mail:
					case ItemType::NetAddr:
					case ItemType::NetAddrPort:
					case ItemType::Label:
					case ItemType::Password:
					case ItemType::String:
					{
						property = new wxStringProperty(iit.Prompt, fullName, iit.DefaultValue.GetString());
						AddPropertyToGrid(propGrid, category, property, iit);

						if (iit.Type == ItemType::Password)
						{
							property->SetAttribute(wxPG_STRING_PASSWORD, true);
						}
						else if (iit.Type == ItemType::Label)
						{
							wxTextValidator tv(wxFILTER_ALPHANUMERIC);
							tv.AddCharIncludes(wxS(" ._-/"));
							property->SetValidator(tv);
						}
						else if (iit.Type == ItemType::Mail)
						{
							wxTextValidator tv(wxFILTER_ALPHANUMERIC);
							tv.AddCharIncludes(wxS("!#$%&'*+-/=?^_`{|}~.@;"));
							property->SetValidator(tv);
						}
						else if (iit.Type == ItemType::NetAddr || iit.Type == ItemType::NetAddrPort)
						{
							wxTextValidator tv(wxFILTER_ALPHANUMERIC);
							tv.AddCharIncludes(wxS(":/._-[]"));
							property->SetValidator(tv);
						}
						break;
					}

					case ItemType::Hyperlink:
					{
						property = new HyperlinkProperty(iit.Prompt, fullName,
							iit.DefaultValue, iit.Caption);
						AddPropertyToGrid(propGrid, category, property, iit);
						break;
					}

					case ItemType::Custom:
					{
						if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(iit.TypeName))
						{
							if (handler->onCreate)
							{
								property = handler->onCreate(propGrid, category, iit, fullName);
								AddPropertyToGrid(propGrid, category, property, iit);
								if (property && handler->onPostAppend)
									handler->onPostAppend(propGrid, property, iit);
							}
						}
						break;
					}

					case ItemType::Void:
					case ItemType::Unknown:
					default:
						break;
				}

				if (property)
				{
					iit.ParentItemManager = itemManager;
					iit.Property = property;
					iit.SyncInitialValue();
					itemManager->ItemMap[fullName] = &page.Items[i];
				}
			}
		}

		wxPanel* CreateSinglePagePanel(wxWindow* parent, DataEntryPage& page,
			IItemManager* itemManager, bool showTitle = true)
		{
			auto* propPanel = new wxPanel(parent);
			auto* propSizer = new wxBoxSizer(wxVERTICAL);

			if ((showTitle && !page.Title.IsEmpty()) || !page.Help.IsEmpty())
			{
				if (showTitle && !page.Title.IsEmpty())
				{
					auto* lblTitle = new wxStaticText(propPanel, wxID_ANY, page.Title);
					wxFont titleFont = lblTitle->GetFont();
					titleFont.MakeBold();
					titleFont.MakeLarger();
					lblTitle->SetFont(titleFont);
					propSizer->Add(lblTitle, 0, wxALL, 5);
				}

				if (!page.Help.IsEmpty())
				{
					auto* lblHelp = new wxStaticText(propPanel, wxID_ANY, page.Help);
					lblHelp->Wrap(400);
					propSizer->Add(lblHelp, 0,
						(showTitle && !page.Title.IsEmpty()) ? (wxLEFT | wxRIGHT | wxBOTTOM) : wxALL, 5);
				}

				propSizer->Add(new wxStaticLine(propPanel, wxID_ANY),
					0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 5);
			}

			const long style = wxPG_BOLD_MODIFIED | wxPG_SPLITTER_AUTO_CENTER | wxPG_TOOLTIPS | wxPG_DESCRIPTION;
			const long extraStyle = wxPG_EX_MODE_BUTTONS | wxPG_EX_ENABLE_TLP_TRACKING |
				wxPG_EX_AUTO_UNSPECIFIED_VALUES | wxPG_EX_HELP_AS_TOOLTIPS;

			auto* propManager = new wxPropertyGridManager(propPanel, myID_PROP_MANAGER,
				wxDefaultPosition, wxDefaultSize, style);
			
			propManager->SetExtraStyle(extraStyle);

#if wxCHECK_VERSION(3, 3, 0)
			propManager->SetValidationFailureBehavior(
				wxPGVFBFlags::MarkCell | wxPGVFBFlags::ShowMessage);
#else
			propManager->SetValidationFailureBehavior(
				wxPG_VFB_MARK_CELL | wxPG_VFB_SHOW_MESSAGE);
#endif
			propManager->SetThemeEnabled(true);

			wxPropertyGridPage* propGrid = propManager->AddPage(page.Name + wxS("_grid"), wxNullBitmap);

#if wxCHECK_VERSION(3, 3, 0)
			propGrid->GetGrid()->AddActionTrigger(wxPGKeyboardAction::Edit, WXK_RETURN);
			propGrid->GetGrid()->AddActionTrigger(wxPGKeyboardAction::NextProperty, WXK_RETURN);
#else
			propGrid->GetGrid()->AddActionTrigger(wxPG_ACTION_EDIT, WXK_RETURN);
			propGrid->GetGrid()->AddActionTrigger(wxPG_ACTION_NEXT_PROPERTY, WXK_RETURN);
#endif
			propGrid->GetGrid()->DedicateKey(WXK_UP);
			propGrid->GetGrid()->DedicateKey(WXK_DOWN);
			propGrid->GetGrid()->DedicateKey(WXK_RETURN);

			PopulateGridWithItems(propGrid, page, itemManager);

			propGrid->GetGrid()->SetColumnProportion(0, 5);
			propGrid->GetGrid()->SetColumnProportion(1, 10);

			propSizer->Add(propManager, 1, wxALL | wxEXPAND, 5);
			propPanel->SetSizer(propSizer);
			propPanel->SetName(page.Name);

			return propPanel;
		}

		wxWindow* CreatePropertyCtrl(IItemManager* itemManager, wxPanel* parent,
			DataEntryPages* pages, wxTreebook** outTreebook = nullptr)
		{
			wxASSERT(pages != nullptr);

			if (pages->empty())
				return nullptr;

			auto* sizer = new wxBoxSizer(wxVERTICAL);
			wxWindow* child = nullptr;

			if (pages->size() > 1)
			{
				auto* treeBook = new wxTreebook(parent, myID_TREE_BOOK, wxDefaultPosition, wxDefaultSize);

				if (wxTreeCtrl* tc = treeBook->GetTreeCtrl())
				{
					long style = tc->GetWindowStyleFlag();
					style &= ~(wxTR_LINES_AT_ROOT | wxTR_HAS_BUTTONS);
					style |= wxTR_NO_BUTTONS | wxTR_NO_LINES;
					tc->SetWindowStyleFlag(style);
					tc->SetIndent(4);
				}

				bool first = true;
				for (auto& page : *pages)
				{
					wxPanel* pagePanel = CreateSinglePagePanel(treeBook, page, itemManager, false);
					treeBook->AddPage(pagePanel, page.Title.IsEmpty() ? page.Name : page.Title, first);
					first = false;
				}

				if (outTreebook)
					*outTreebook = treeBook;

				child = treeBook;
			}
			else
			{
				if (outTreebook)
					*outTreebook = nullptr;

				child = CreateSinglePagePanel(parent, pages->front(), itemManager);
			}

			sizer->Add(child, 1, wxALL | wxEXPAND, 2);
			parent->SetSizer(sizer);
			sizer->SetSizeHints(parent);
			parent->Layout();
			sizer->Fit(parent);

			return child;
		}

		void CommitGridPages(const DataEntryPages* pages)
		{
			if (!pages)
				return;

			for (const auto& page : *pages)
			{
				for (const auto& item : page.Items)
				{
					if (item.Property && item.Property->GetGrid())
					{
						item.Property->GetGrid()->CommitChangesFromEditor();
						break;
					}
				}
			}
		}

		void HandleGridPropertyChangingNoController(wxPropertyGridEvent& event)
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

			wxString errMsg;
			if (DataEntryController::ItemValidation(*item, event.GetPropertyValue(), &errMsg))
			{
				event.Skip();
			}
			else
			{
				if (!errMsg.IsEmpty())
					event.SetValidationFailureMessage(errMsg);
				event.Veto();
			}
		}

		bool ValidateGridPages(DataEntryPages* pages,
			const DataEntryControllerHandle& interaction,
			const std::function<void(wxPGProperty*, size_t)>& focusFn,
			bool showError = true)
		{
			if (!pages)
				return true;

			CommitGridPages(pages);

			for (size_t pageIdx = 0; pageIdx < pages->size(); ++pageIdx)
			{
				auto& page = pages->at(pageIdx);

				for (auto& iit : page.Items)
				{
					if (iit.Property && iit.HasValue() &&
						iit.Property->IsEnabled() && !iit.Readonly)
					{
						bool ok = false;
						wxString errMsg;

						if (interaction)
						{
							interaction->ClearValidationError();
							ok = interaction->ValidateItem(iit, iit.Property->GetValue());
							errMsg = interaction->GetValidationError();
						}
						else
						{
							ok = DataEntryController::ItemValidation(iit, iit.Property->GetValue(), &errMsg);
						}

						if (!ok)
						{
							if (showError)
							{
								if (focusFn)
									focusFn(iit.Property, pageIdx);

								if (!errMsg.IsEmpty())
								{
									if (iit.Property->GetGrid())
										iit.Property->GetGrid()->ShowPropertyError(iit.Property, errMsg);
									else
										wxMessageBox(errMsg, detail::GetAppTitleFallback(), wxICON_WARNING);
								}
							}
							return false;
						}
					}
				}
			}

			if (interaction)
			{
				interaction->ClearValidationError();
				if (!interaction->ValidateItem(pages))
				{
					if (showError && !interaction->GetValidationError().IsEmpty())
						wxMessageBox(interaction->GetValidationError(), detail::GetAppTitleFallback(), wxICON_WARNING);
					return false;
				}
			}

			return true;
		}
	}

	// ---------------------------------------------------------------------------
	// DataEntryItem

	DataEntryItem::DataEntryItem()
	{
		m_initialValue.MakeNull();
	}

	DataEntryItem::DataEntryItem(const wxString& name, ItemType type, const wxString& typeName,
		const wxString& defaultValue, const wxString& prompt, const wxString& help, bool required)
		: Name(name)
		, Help(help)
		, Type(type)
		, TypeName(typeName)
		, Prompt(prompt)
		, DefaultValue(defaultValue)
		, Required(required)
	{
		m_initialValue.MakeNull();
	}

	DataEntryItem::DataEntryItem(const DataEntryItem& other)
		: wxClientDataContainer()
		, Name(other.Name)
		, Help(other.Help)
		, Type(other.Type)
		, TypeName(other.TypeName)
		, Prompt(other.Prompt)
		, DefaultValue(other.DefaultValue)
		, Um(other.Um)
		, Min(other.Min)
		, Max(other.Max)
		, Precision(other.Precision)
		, Items(other.Items)
		, Required(other.Required)
		, DisableCondition(other.DisableCondition)
		, Readonly(other.Readonly)
		, FileWildcard(other.FileWildcard)
		, Caption(other.Caption)
		, Property(other.Property)
		, ParentItemManager(other.ParentItemManager)
		, m_initialValue(other.m_initialValue)
	{
	}

	DataEntryItem& DataEntryItem::operator=(const DataEntryItem& other)
	{
		if (this != &other)
		{
			Name = other.Name;
			Help = other.Help;
			Type = other.Type;
			TypeName = other.TypeName;
			Prompt = other.Prompt;
			DefaultValue = other.DefaultValue;
			Um = other.Um;
			Min = other.Min;
			Max = other.Max;
			Precision = other.Precision;
			Items = other.Items;
			Required = other.Required;
			DisableCondition = other.DisableCondition;
			Readonly = other.Readonly;
			FileWildcard = other.FileWildcard;
			Caption = other.Caption;
			Property = other.Property;
			ParentItemManager = other.ParentItemManager;
			m_initialValue = other.m_initialValue;
		}
		return *this;
	}

	bool DataEntryItem::HasValue() const
	{
		if (Type == ItemType::Void || Type == ItemType::Category || Type == ItemType::Hyperlink)
    		return false;

		if (Type == ItemType::Custom)
		{
			if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
				return handler->hasValue;
		}
		return true;
	}

	bool DataEntryItem::IsNumber() const
	{
		switch (Type)
		{
			case ItemType::Float:
			case ItemType::Int:
			case ItemType::UInt:
			case ItemType::Hex:
				return true;
			case ItemType::Custom:
				if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
					return handler->isNumeric;
				return false;
			default:
				return false;
		}
	}

	bool DataEntryItem::IsFloat() const
	{
		if (Type == ItemType::Float)
			return true;
		if (Type == ItemType::Custom)
		{
			if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
				return handler->isFloat;
		}
		return false;
	}

	bool DataEntryItem::IsOptions() const
	{
		switch (Type)
		{
			case ItemType::Choice:
			case ItemType::ChoiceIndex:
			case ItemType::Enum:
			case ItemType::Flags:
			case ItemType::MultiChoice:
				return true;
			case ItemType::Custom:
				if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
					return handler->isOptions;
				return false;
			default:
				return false;
		}
	}

	bool DataEntryItem::IsString() const
	{
		switch (Type)
		{
			case ItemType::LongString:
			case ItemType::String:
			case ItemType::Label:
				return true;
			case ItemType::Custom:
				if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
					return handler->isString;
				return false;
			default:
				return false;
		}
	}

	void DataEntryItem::EvaluateDisableCondition(bool restoreDefault)
	{
		if (!ParentItemManager || !Property || DisableCondition.IsEmpty() || Readonly)
			return;

		const bool prevEnabled = Property->IsEnabled();

		auto lookup = [this](const wxString& path) -> wxVariant
		{
			const auto& map = ParentItemManager->ItemMap;
			auto it = map.find(path);
			if (it != map.end() && it->second)
				return it->second->GetItemValue();

			for (const auto& kv : map)
			{
				if (kv.first.IsSameAs(path, false) && kv.second)
					return kv.second->GetItemValue();
			}

			if (!path.Contains(wxS("/")))
			{
				const wxString suffix = wxS("/") + path;
				for (const auto& kv : map)
				{
					if (kv.first.Right(suffix.Length()).IsSameAs(suffix, false) && kv.second)
						return kv.second->GetItemValue();
				}
			}

			wxLogWarning(wxS("wxJDE: disable_if target property '%s' not found."), path);
			return wxVariant();
		};

		const bool disable = detail::EvaluateDisableIf(DisableCondition, lookup);
		Property->Enable(!disable);

		if (restoreDefault && !prevEnabled && Property->IsEnabled())
		{
			if (!DefaultValue.IsNull() && !DefaultValue.GetString().IsEmpty())
				SetItemValue(DefaultValue, false);
		}
	}

	bool DataEntryItem::SetItemValue(const wxVariant& value, bool updateInitial)
	{
		if (updateInitial)
			m_initialValue.MakeNull();

		if (!Property)
			return false;

		if (value.IsNull())
		{
			if (Property->GetGrid())
				Property->GetGrid()->SetPropertyValueUnspecified(Property);
			else
				Property->SetValueToUnspecified();
			Property->RefreshEditor();
			return true;
		}

		bool handled = true;

		switch (Type)
		{
			case ItemType::Bool:
				Property->SetValue(value.IsType(wxS("bool"))
					? value.GetBool()
					: detail::ToBool(value.GetString()));
				break;

			case ItemType::Date:
				if (value.IsType(wxS("datetime")))
				{
					Property->SetValue(value.GetDateTime());
				}
				else
				{
					wxDateTime dt;
					if (detail::ParseDate(value.GetString(), &dt))
						Property->SetValue(dt);
					else
						Property->SetValueToUnspecified();
				}
				break;

			case ItemType::Dir:
			case ItemType::File:
			case ItemType::FileFullPath:
			case ItemType::Label:
			case ItemType::Mail:
			case ItemType::NetAddr:
			case ItemType::NetAddrPort:
			case ItemType::Password:
			case ItemType::String:
			case ItemType::LongString:
			case ItemType::Hyperlink:
				Property->SetValue(value.GetString());
				break;

			case ItemType::Enum:
			case ItemType::ChoiceIndex:
			{
				const long idx = VariantToLong(value, -1);
				if (idx >= 0 && idx < static_cast<long>(Items.size()))
					Property->SetValue(idx);
				else
					Property->SetValueToUnspecified();
				break;
			}

			case ItemType::Flags:
				Property->SetValue(VariantToLong(value, 0));
				break;

			case ItemType::Float:
				Property->SetValue(VariantToDouble(value, 0.0));
				break;

			case ItemType::Int:
				Property->SetValue(wxLongLong(VariantToLongLong(value, 0)));
				break;

			case ItemType::UInt:
				Property->SetValue(wxULongLong(VariantToULongLong(value, 0)));
				break;

			case ItemType::Hex:
				if (value.IsType(wxS("string")))
					Property->SetValue(value.GetString());
				else
					Property->SetValue(wxString::Format(wxS("%08llX"),
						static_cast<unsigned long long>(VariantToULongLong(value, 0))));
				break;

			case ItemType::Choice:
			{
				const int sel = Items.Index(value.GetString(), false);
				if (sel != wxNOT_FOUND)
					Property->SetValue(static_cast<long>(sel));
				else
					Property->SetValueToUnspecified();
				break;
			}

			case ItemType::MultiChoice:
			{
				if (value.IsType(wxS("arrstring")))
				{
					Property->SetValue(value);
				}
				else
				{
					wxArrayString ar;
					detail::Split(ar, value.GetString(), wxS(";,|"), true, true);
					Property->SetValue(ar);
				}
				break;
			}

			case ItemType::Category:
				Property->SetValue(value);
				break;

			case ItemType::Custom:
			{
				handled = false;
				if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
				{
					if (handler->onSetValue)
						handled = handler->onSetValue(*this, value);
				}
				break;
			}

			default:
				handled = false;
				break;
		}

		if (!handled)
			return false;

		if (updateInitial)
			m_initialValue = Property->GetValue();

		Property->RefreshEditor();
		return true;
	}

	void DataEntryItem::SyncInitialValue()
	{
		if (Property)
			m_initialValue = Property->GetValue();
	}

	wxVariant DataEntryItem::GetItemValue() const
	{
		if (!Property)
			return wxVariant();

		if (Type == ItemType::Enum || Type == ItemType::ChoiceIndex)
		{
			if (Property->IsValueUnspecified())
				return -1L;
			return static_cast<long>(Property->GetChoiceSelection());
		}

		if (Type == ItemType::Choice)
		{
			if (Items.IsEmpty() || Property->IsValueUnspecified())
				return wxString();

			const int pos = Property->GetChoiceSelection();
			if (pos >= 0 && pos < static_cast<int>(Items.size()))
				return Items[static_cast<size_t>(pos)];

			return wxString();
		}

		if (Type == ItemType::Custom)
		{
			if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(TypeName))
			{
				if (handler->onGetValue)
					return handler->onGetValue(*this);
			}
		}

		return Property->GetValue();
	}

	void DataEntryItem::DisableItem(bool dis, bool unspecified)
	{
		if (!Property)
			return;

		if (unspecified)
			Property->SetValueToUnspecified();

		if (Property->GetGrid())
			Property->GetGrid()->EnableProperty(Property, !dis);
		else
			Property->Enable(!dis);
	}

	void DataEntryItem::SetReadOnly(bool ro)
	{
		Readonly = ro;
		ApplyPropertyReadOnlyStyle(Property, ro);
	}

	bool DataEntryItem::HasValueChanged() const
	{
		if (!Property || !HasValue())
			return false;
		
		const wxVariant v1 = Property->GetValue();

		auto isEmptyOrNull = [] (const wxVariant& v) -> bool
			{
				if (v.IsNull())
					return true;
				if (v.IsType(wxS("string")))
					return v.GetString().IsEmpty();
				if (v.IsType(wxS("datetime")))
					return !v.GetDateTime().IsValid();
				if (v.IsType(wxS("arrstring")))
					return v.GetArrayString().IsEmpty();
				return false;
			};

		// Two empty/null/unspecified values are equivalent (not modified)
		if (isEmptyOrNull(v1) && isEmptyOrNull(m_initialValue))
			return false;

		// One is null and the other holds a non-empty value
		if (v1.IsNull() != m_initialValue.IsNull())
			return true;

		if (v1.IsType(wxS("datetime")) && m_initialValue.IsType(wxS("datetime")))
			return v1.GetDateTime() != m_initialValue.GetDateTime();

		return !(v1 == m_initialValue);
	}

	// ---------------------------------------------------------------------------
	// DataEntryPage

	DataEntryPage::DataEntryPage(IItemManager* itemManager, const wxString& name,
		const wxString& title, const wxString& help, const DataEntryItems& items)
		: Name(name)
		, Title(title)
		, Help(help)
		, Items(items)
		, ItemManager(itemManager)
	{
	}

	wxVariant DataEntryPage::GetItemValue(const wxString& itemName) const
	{
		for (const auto& it : Items)
		{
			if (it.HasValue() && it.Name.IsSameAs(itemName, false))
				return it.GetItemValue();
		}
		return wxVariant();
	}

	void DataEntryPage::SetItemValue(const wxString& itemName, const wxVariant& value)
	{
		for (auto& it : Items)
		{
			if (it.HasValue() && it.Name.IsSameAs(itemName, false))
			{
				it.SetItemValue(value);
				UpdateItemsState(false);
				break;
			}
		}
	}

	void DataEntryPage::DisableItem(const wxString& itemName, bool dis)
	{
		for (auto& it : Items)
		{
			if (it.Name.IsSameAs(itemName, false))
			{
				it.DisableItem(dis);
				UpdateItemsState();
				break;
			}
		}
	}

	void DataEntryPage::SetItemClientData(const wxString& itemName, wxClientData* cdata)
	{
		for (auto& it : Items)
		{
			if (it.HasValue() && it.Name.IsSameAs(itemName, false))
			{
				it.SetClientObject(cdata);
				break;
			}
		}
	}

	void DataEntryPage::SetItemClientData(const wxString& itemName, void* cdata)
	{
		for (auto& it : Items)
		{
			if (it.HasValue() && it.Name.IsSameAs(itemName, false))
			{
				it.SetClientData(cdata);
				break;
			}
		}
	}

	wxString DataEntryPage::GetJsonSettings() const
	{
		Json::Value root;
		Json::Value items(Json::objectValue);

		for (const auto& it : Items)
		{
			const wxVariant value = it.GetItemValue();
			const std::string key = detail::ToUtf8(it.Name);

			switch (it.Type)
			{
				case ItemType::Bool:
					items[key] = (!value.IsNull() && value.IsType(wxS("bool")))
						? value.GetBool()
						: detail::ToBool(value.GetString());
					break;

				case ItemType::ChoiceIndex:
				case ItemType::Enum:
				case ItemType::Flags:
					items[key] = static_cast<Json::Int64>(VariantToLong(value, 0));
					break;

				case ItemType::Int:
					items[key] = static_cast<Json::Int64>(VariantToLongLong(value, 0));
					break;

				case ItemType::UInt:
					items[key] = static_cast<Json::UInt64>(VariantToULongLong(value, 0));
					break;

				case ItemType::Float:
					items[key] = VariantToDouble(value, 0.0);
					break;

				case ItemType::Choice:
				{
					const wxString strVal = value.GetString();
					if (detail::IsNumber(strVal))
					{
						if (detail::IsInteger(strVal))
						{
							wxLongLong_t iv = 0;
							strVal.ToLongLong(&iv, 10);
							items[key] = static_cast<Json::Int64>(iv);
						}
						else
						{
							double dv = 0.0;
							strVal.ToCDouble(&dv);
							items[key] = dv;
						}
					}
					else
					{
						items[key] = detail::ToUtf8(strVal);
					}
					break;
				}

				case ItemType::Date:
				{
					if (value.IsType(wxS("datetime")) && value.GetDateTime().IsValid())
						items[key] = detail::ToUtf8(value.GetDateTime().FormatISODate());
					else
						items[key] = detail::ToUtf8(value.GetString());
					break;
				}

				case ItemType::MultiChoice:
				{
					if (value.IsType(wxS("arrstring")))
						items[key] = detail::ToUtf8(wxJoin(value.GetArrayString(), ';', '\0'));
					else
						items[key] = detail::ToUtf8(value.GetString());
					break;
				}

				case ItemType::Dir:
				case ItemType::File:
				case ItemType::FileFullPath:
				case ItemType::String:
				case ItemType::LongString:
				case ItemType::Label:
				case ItemType::Mail:
				case ItemType::NetAddr:
				case ItemType::NetAddrPort:
				case ItemType::Password:
				case ItemType::Hex:
					items[key] = detail::ToUtf8(value.GetString());
					break;

				case ItemType::Custom:
					if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(it.TypeName))
					{
						if (handler->hasValue && handler->onToJson)
							items[key] = handler->onToJson(it, value);
					}
					break;

				case ItemType::Category:
				case ItemType::Void:
				case ItemType::Hyperlink:
				default:
					break;
			}
		}

		root[detail::ToUtf8(Name)] = items;
		return detail::JsonToString(root);
	}

	bool DataEntryPage::SetJsonSettings(const wxString& jsonSettings)
	{
		Json::Value root;
		wxString err;
		if (!detail::ParseJson(jsonSettings, root, &err))
		{
			wxMessageBox(
				wxString::Format(wxS("%s\n%s"), err, jsonSettings),
				detail::GetAppTitleFallback(), wxICON_WARNING);
			return false;
		}

		if (root.isNull())
			return false;

		if (root.isMember("description") && root["description"].isString())
			Help = detail::FromUtf8(root["description"].asString());

		const std::string pageKey = detail::ToUtf8(Name);
		if (!root.isMember(pageKey))
			return false;

		const Json::Value& pageObj = root[pageKey];
		if (!pageObj.isObject())
			return false;

		wxString itemErrors;

		for (auto& it : Items)
		{
			const std::string propKey = detail::ToUtf8(it.Name);
			if (!pageObj.isMember(propKey))
				continue;

			const Json::Value& value = pageObj[propKey];

			switch (it.Type)
			{
				case ItemType::Bool:
					if (!value.isBool())
					{
						itemErrors += wxString::Format(wxS("- %s: expected boolean value\n"), it.Name);
						continue;
					}
					it.SetItemValue(value.asBool());
					break;

				case ItemType::Choice:
				case ItemType::Date:
				case ItemType::Dir:
				case ItemType::File:
				case ItemType::FileFullPath:
				case ItemType::LongString:
				case ItemType::String:
				case ItemType::Label:
				case ItemType::Mail:
				case ItemType::NetAddr:
				case ItemType::NetAddrPort:
				case ItemType::Password:
				case ItemType::Hex:
					if (value.isObject() || value.isArray())
					{
						itemErrors += wxString::Format(wxS("- %s: expected scalar value\n"), it.Name);
						continue;
					}
					it.SetItemValue(JsonScalarToWxString(value));
					break;

				case ItemType::MultiChoice:
					if (value.isArray())
					{
						wxArrayString ar;
						for (const auto& elem : value)
							ar.Add(JsonScalarToWxString(elem));
						it.SetItemValue(wxVariant(ar));
					}
					else if (!value.isObject())
					{
						it.SetItemValue(JsonScalarToWxString(value));
					}
					else
					{
						itemErrors += wxString::Format(wxS("- %s: expected array or string value\n"), it.Name);
						continue;
					}
					break;

				case ItemType::Float:
					if (!value.isNumeric())
					{
						itemErrors += wxString::Format(wxS("- %s: expected numeric value\n"), it.Name);
						continue;
					}
					it.SetItemValue(value.asDouble());
					break;

				case ItemType::ChoiceIndex:
				case ItemType::Enum:
				case ItemType::Flags:
				case ItemType::Int:
					if (!value.isInt64() && !value.isInt())
					{
						itemErrors += wxString::Format(wxS("- %s: expected integer value\n"), it.Name);
						continue;
					}
					it.SetItemValue(wxLongLong(static_cast<wxLongLong_t>(value.asInt64())));
					break;

				case ItemType::UInt:
					if (!value.isUInt64() && !(value.isInt64() && value.asInt64() >= 0))
					{
						itemErrors += wxString::Format(wxS("- %s: expected unsigned integer value\n"), it.Name);
						continue;
					}
					it.SetItemValue(wxULongLong(static_cast<wxULongLong_t>(value.asUInt64())));
					break;

				case ItemType::Custom:
					if (const auto* handler = PropertyTypeRegistry::Get().FindCustom(it.TypeName))
					{
						if (handler->hasValue && handler->onFromJson)
						{
							wxVariant parsed;
							wxString customErr;
							if (!handler->onFromJson(it, value, parsed, &customErr))
							{
								itemErrors += wxString::Format(wxS("- %s: %s\n"),
									it.Name,
									customErr.IsEmpty() ? wxString(wxS("invalid JSON value")) : customErr);
								continue;
							}
							it.SetItemValue(parsed);
						}
					}
					break;

				case ItemType::Category:
				case ItemType::Void:
				case ItemType::Hyperlink:
				default:
					break;
			}
		}

		UpdateItemsState(false);

		if (!itemErrors.IsEmpty())
		{
			wxMessageBox(
				wxString::Format(
					_("Some settings could not be loaded because their JSON type is invalid:\n\n%s"),
					itemErrors),
				detail::GetAppTitleFallback(),
				wxICON_WARNING);
		}

		return true;
	}

	bool DataEntryPage::HasValueChanged() const
	{
		for (const auto& it : Items)
		{
			if (it.HasValueChanged())
				return true;
		}
		return false;
	}

	void DataEntryPage::UpdateItemsState(bool restoreDefaults)
	{
		for (auto& it : Items)
		{
			it.EvaluateDisableCondition(restoreDefaults);
		}
	}

	// ---------------------------------------------------------------------------
	// DataEntryPanel

	wxBEGIN_EVENT_TABLE(DataEntryPanel, wxPanel)
		EVT_PG_CHANGED(myID_PROP_MANAGER, DataEntryPanel::OnPropertyChanged)
		EVT_PG_CHANGING(myID_PROP_MANAGER, DataEntryPanel::OnPropertyChanging)
	wxEND_EVENT_TABLE()

	DataEntryPanel::DataEntryPanel(IItemManager* itemManager, DataEntryPages* pages,
		DataEntryControllerHandle interaction, wxWindow* parent, wxWindowID id,
		const wxPoint& pos, const wxSize& sz)
		: wxPanel(parent, id, pos, sz, wxFULL_REPAINT_ON_RESIZE)
		, m_itemManager(itemManager)
		, m_pages(pages)
		, m_interaction(std::move(interaction))
	{
		wxASSERT(m_pages != nullptr && m_itemManager != nullptr);

		if (m_interaction)
			m_interaction->m_itemManager = m_itemManager;

		CreatePropertyCtrl(m_itemManager, this, m_pages, &m_treeBook);
	}

	DataEntryPanel::~DataEntryPanel()
	{
		if (m_interaction && m_interaction->m_itemManager == m_itemManager)
			m_interaction->m_itemManager = nullptr;

		DestroyChildren();

		if (m_pages)
		{
			m_pages->clear();
			delete m_pages;
			m_pages = nullptr;
		}
	}

	void DataEntryPanel::OnPropertyChanging(wxPropertyGridEvent& event)
	{
		if (m_interaction)
			m_interaction->OnPropertyChanging(event);
		else
			HandleGridPropertyChangingNoController(event);
	}

	void DataEntryPanel::OnPropertyChanged(wxPropertyGridEvent& event)
	{
		UpdateItemsState(true);

		if (m_interaction)
			m_interaction->OnPropertyChanged(event);
		else
			event.Skip();
	}

	void DataEntryPanel::UpdateItemsState(bool restoreDefault)
	{
		if (!m_pages)
			return;
		for (auto& it : *m_pages)
			it.UpdateItemsState(restoreDefault);
	}

	void DataEntryPanel::CommitChanges() const
	{
		CommitGridPages(m_pages);
	}

	void DataEntryPanel::FocusProperty(wxPGProperty* prop, size_t pageIdx)
	{
		if (m_treeBook && pageIdx < m_treeBook->GetPageCount())
		{
			if (m_treeBook->GetSelection() != static_cast<int>(pageIdx))
				m_treeBook->ChangeSelection(pageIdx);
		}

		if (prop && prop->GetGrid())
		{
			wxPropertyGrid* grid = prop->GetGrid();
			grid->EnsureVisible(prop);
			grid->SelectProperty(prop, true);
			grid->SetFocus();
		}
	}

	bool DataEntryPanel::ValidateItem() const
	{
		return ValidateGridPages(m_pages, m_interaction,
			[this](wxPGProperty* p, size_t idx)
			{
				const_cast<DataEntryPanel*>(this)->FocusProperty(p, idx);
			});
	}

	// ---------------------------------------------------------------------------
	// DataEntryWizardPage

	wxBEGIN_EVENT_TABLE(DataEntryWizardPage, wxWizardPageSimple)
		EVT_PG_CHANGED(myID_PROP_MANAGER, DataEntryWizardPage::OnPropertyChanged)
		EVT_PG_CHANGING(myID_PROP_MANAGER, DataEntryWizardPage::OnPropertyChanging)
	wxEND_EVENT_TABLE()

	DataEntryWizardPage::DataEntryWizardPage(IItemManager* itemManager, DataEntryPages* pages,
		DataEntryControllerHandle interaction, wxWindow* parent, wxWindowID WXUNUSED(id),
		const wxPoint& WXUNUSED(pos), const wxSize& WXUNUSED(sz))
		: wxWizardPageSimple(static_cast<wxWizard*>(parent))
		, m_itemManager(itemManager)
		, m_pages(pages)
		, m_interaction(std::move(interaction))
	{
		wxASSERT(m_pages != nullptr && m_itemManager != nullptr);

		if (m_interaction)
			m_interaction->m_itemManager = m_itemManager;

		CreatePropertyCtrl(m_itemManager, this, m_pages);
		UpdateItemsState();
	}

	DataEntryWizardPage::~DataEntryWizardPage()
	{
		if (m_interaction && m_interaction->m_itemManager == m_itemManager)
			m_interaction->m_itemManager = nullptr;

		DestroyChildren();

		if (m_pages)
		{
			m_pages->clear();
			delete m_pages;
			m_pages = nullptr;
		}
	}

	void DataEntryWizardPage::OnPropertyChanging(wxPropertyGridEvent& event)
	{
		if (m_interaction)
			m_interaction->OnPropertyChanging(event);
		else
			HandleGridPropertyChangingNoController(event);
	}

	void DataEntryWizardPage::OnPropertyChanged(wxPropertyGridEvent& event)
	{
		UpdateItemsState(true);

		if (m_interaction)
			m_interaction->OnPropertyChanged(event);
		else
			event.Skip();
	}

	void DataEntryWizardPage::UpdateItemsState(bool restoreDefault)
	{
		if (!m_pages)
			return;
		for (auto& it : *m_pages)
			it.UpdateItemsState(restoreDefault);
	}

	void DataEntryWizardPage::CommitChanges() const
	{
		CommitGridPages(m_pages);
	}

	bool DataEntryWizardPage::ValidateItem(bool showError) const
	{
		return ValidateGridPages(m_pages, m_interaction,
			[](wxPGProperty* prop, size_t)
			{
				if (prop && prop->GetGrid())
				{
					wxPropertyGrid* grid = prop->GetGrid();
					grid->EnsureVisible(prop);
					grid->SelectProperty(prop, true);
					grid->SetFocus();
				}
			},
			showError);
	}

	// ---------------------------------------------------------------------------
	// Factory functions

	wxVector<DataEntryWizardPage*> CreatePropertiesWizardPages(IItemManager* itemManager, wxWizard* parent,
		const wxString& settingsDefinition, DataEntryControllerHandle itemInteract)
	{
		wxVector<DataEntryWizardPage*> result;
		DataEntryPages* pages = CreatePropertiesPages(itemManager, settingsDefinition);

		if (pages)
		{
			for (auto& page : *pages)
			{
				auto* singlePageVec = new DataEntryPages();
				singlePageVec->push_back(std::move(page));
				result.push_back(new DataEntryWizardPage(itemManager, singlePageVec, itemInteract, parent));
			}
			delete pages;
		}

		return result;
	}

	DataEntryPanel* CreatePropertiesPanel(IItemManager* itemManager, wxWindow* parent, wxWindowID id,
		const wxString& settingsDefinition, DataEntryControllerHandle itemInteract)
	{
		DataEntryPages* pages = CreatePropertiesPages(itemManager, settingsDefinition);
		if (pages)
			return new DataEntryPanel(itemManager, pages, std::move(itemInteract), parent, id);
		return nullptr;
	}

	// ---------------------------------------------------------------------------
	// DataEntryDialog

	wxBEGIN_EVENT_TABLE(DataEntryDialog, wxDialog)
		EVT_BUTTON(wxID_OK, DataEntryDialog::OnOkButtonClick)
		EVT_BUTTON(wxID_CANCEL, DataEntryDialog::OnCancelButtonClick)
		EVT_CLOSE(DataEntryDialog::OnCloseWindow)
		EVT_TREEBOOK_PAGE_CHANGED(myID_TREE_BOOK, DataEntryDialog::OnTreebookPageChanged)
		EVT_TREEBOOK_PAGE_CHANGING(myID_TREE_BOOK, DataEntryDialog::OnTreebookPageChanging)
		EVT_SIZE(DataEntryDialog::OnResize)
	wxEND_EVENT_TABLE()

	DataEntryDialog::DataEntryDialog(const wxString& jsonDefinition,
		DataEntryControllerHandle controller, wxWindow* parent, const wxString& title,
		const wxPoint& pos, const wxSize& size, long style, void* userContext)
		: wxDialog(parent, wxID_ANY, title, pos, size, style)
		, IItemManager(userContext)
	{
		InitDialogUi(jsonDefinition, wxEmptyString, true, std::move(controller), size);
	}

	DataEntryDialog::DataEntryDialog(const wxString& jsonBasicDefinition,
		const wxString& jsonSettingsDefinition, DataEntryControllerHandle controller,
		wxWindow* parent, const wxString& title, const wxPoint& pos, const wxSize& size,
		long style, void* userContext)
		: wxDialog(parent, wxID_ANY, title, pos, size, style)
		, IItemManager(userContext)
	{
		InitDialogUi(jsonBasicDefinition, jsonSettingsDefinition, false, std::move(controller), size);
	}

	std::unique_ptr<DataEntryDialog> DataEntryDialog::FromRegistry(
		const wxString& registryName, DataEntryControllerHandle controller,
		wxWindow* parent, const wxString& title, const wxPoint& pos, const wxSize& size,
		long style, void* userContext)
	{
		const wxString json = SettingsRegistry::Get().GetJson(registryName);
		return std::make_unique<DataEntryDialog>(json, std::move(controller), parent, title,
			pos, size, style, userContext);
	}

	std::unique_ptr<DataEntryDialog> DataEntryDialog::FromRegistry(
		const wxString& basicRegistryName, const wxString& specificRegistryName,
		DataEntryControllerHandle controller, wxWindow* parent, const wxString& title,
		const wxPoint& pos, const wxSize& size, long style, void* userContext)
	{
		const wxString basicJson = basicRegistryName.IsEmpty()
			? wxString() : SettingsRegistry::Get().GetJson(basicRegistryName);
		const wxString specJson = specificRegistryName.IsEmpty()
			? wxString() : SettingsRegistry::Get().GetJson(specificRegistryName);
		return std::make_unique<DataEntryDialog>(basicJson, specJson, std::move(controller), parent, title,
			pos, size, style, userContext);
	}

	std::unique_ptr<DataEntryDialog> DataEntryDialog::FromFile(
		const wxString& jsonFilePath, DataEntryControllerHandle controller,
		wxWindow* parent, const wxString& title, const wxPoint& pos, const wxSize& size,
		long style, void* userContext)
	{
		wxString err;
		const wxString json = SettingsRegistry::LoadJsonFromFile(jsonFilePath, &err);
		if (json.IsEmpty() && !err.IsEmpty())
			wxMessageBox(err, detail::GetAppTitleFallback(), wxICON_WARNING, parent);

		return std::make_unique<DataEntryDialog>(json, std::move(controller), parent, title,
			pos, size, style, userContext);
	}

	void DataEntryDialog::InitDialogUi(const wxString& jsonBasicDefinition,
		const wxString& jsonSettingsDefinition, bool singleSchemaMode,
		DataEntryControllerHandle controller, const wxSize& size)
	{
		SetSizeHints(wxDefaultSize, wxDefaultSize);
		auto* bSizer = new wxBoxSizer(wxVERTICAL);

		wxString json;
		if (singleSchemaMode)
		{
			json = detail::ExpandHexValuesInString(jsonBasicDefinition);
			m_specificSettingsBasePageIdx = 0;
		}
		else if (!jsonSettingsDefinition.IsEmpty() && !jsonBasicDefinition.IsEmpty())
		{
			wxArrayInt ari;
			wxArrayString ars;
			ars.Add(detail::ExpandHexValuesInString(jsonBasicDefinition));
			ars.Add(detail::ExpandHexValuesInString(jsonSettingsDefinition));
			json = MergeSettings(ars, &ari);
			if (ari.size() == ars.size())
				m_specificSettingsBasePageIdx = ari[0];
		}
		else if (!jsonSettingsDefinition.IsEmpty())
		{
			json = detail::ExpandHexValuesInString(jsonSettingsDefinition);
			m_specificSettingsBasePageIdx = 0;
		}
		else
		{
			json = detail::ExpandHexValuesInString(jsonBasicDefinition);
		}

		if (!json.IsEmpty())
		{
			m_panel = CreatePropertiesPanel(this, this, wxID_ANY, json, controller);
			if (m_panel)
				bSizer->Add(m_panel, 1, wxEXPAND, 0);
		}

		auto* sdbSizer = new wxStdDialogButtonSizer();
		auto* btnOK = new wxButton(this, wxID_OK);
		btnOK->SetToolTip(_("Confirm data entry."));
		sdbSizer->AddButton(btnOK);

		auto* btnCancel = new wxButton(this, wxID_CANCEL);
		btnCancel->SetToolTip(_("Cancel data entry."));
		sdbSizer->AddButton(btnCancel);
		sdbSizer->Realize();

		auto* bottomSizer = new wxBoxSizer(wxHORIZONTAL);

		bool hasRequired = false;
		if (auto* pages = GetDataEntryPages())
		{
			for (const auto& page : *pages)
			{
				for (const auto& item : page.Items)
				{
					if (item.Required)
					{
						hasRequired = true;
						break;
					}
				}
				if (hasRequired)
					break;
			}
		}

		if (hasRequired)
		{
			auto* lblReq = new wxStaticText(this, wxID_ANY, _("* Required field"));
			wxFont f = lblReq->GetFont();
			f.MakeSmaller();
			lblReq->SetFont(f);
			lblReq->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
			bottomSizer->Add(lblReq, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 8);
		}

		bottomSizer->AddStretchSpacer(1);
		bottomSizer->Add(sdbSizer, 0, wxALIGN_CENTER_VERTICAL);
		bSizer->Add(bottomSizer, 0, wxEXPAND | wxALL, 5);

		SetSizer(bSizer);
		bSizer->SetSizeHints(this);

		const wxSize minSz = GetMinSize();
		SetMinSize(minSz);

		wxSize targetSz = minSz;
		if (size.x > 0) targetSz.x = wxMax(size.x, minSz.x);
		if (size.y > 0) targetSz.y = wxMax(size.y, minSz.y);
		SetSize(targetSz);

		Layout();
		CentreOnParent();

		const bool isMulti = (GetDataEntryPages() && GetDataEntryPages()->size() > 1);
		SetName(wxString::Format(wxS("DataEntryDialog.%s.%s"),
			GetTitle(), isMulti ? wxS("multi") : wxS("single")));

		if (HasFlag(wxRESIZE_BORDER))
			wxPersistenceManager::Get().RegisterAndRestore(this);

		if (m_panel)
		{
			if (auto* pages = GetDataEntryPages())
			{
				for (auto& page : *pages)
					page.UpdateItemsState(false);
			}

			if (controller)
			{
				controller->InitializeEntryFields(this);
				if (auto* pages = GetDataEntryPages())
				{
					for (auto& page : *pages)
					{
						page.UpdateItemsState();
						for (auto& item : page.Items)
							item.SyncInitialValue();
					}
				}
			}
		}
	}

	void DataEntryDialog::OnTreebookPageChanged(wxTreebookEvent& event)
	{
		if (DataEntryPages* p = GetDataEntryPages())
		{
			for (auto& it : *p)
				it.UpdateItemsState(false);

			const int sel = event.GetSelection();
			if (sel >= 0 && sel < static_cast<int>(p->size()))
			{
				for (auto& item : p->at(static_cast<size_t>(sel)).Items)
				{
					if (item.Property && item.Property->GetGrid())
					{
						item.Property->GetGrid()->SetFocus();
						break;
					}
				}
			}
		}

		event.Skip();
	}

	void DataEntryDialog::OnTreebookPageChanging(wxTreebookEvent& event)
	{
		if (m_panel)
			m_panel->CommitChanges();
		event.Skip();
	}

	void DataEntryDialog::OnResize(wxSizeEvent& event)
	{
		event.Skip();
	}

	wxString DataEntryDialog::GetJsonSettings(const wxString& pageName) const
	{
		if (pageName.IsEmpty() && m_specificSettingsBasePageIdx == wxNOT_FOUND)
			return wxEmptyString;

		DataEntryPages* p = GetDataEntryPages();
		if (!p)
			return wxEmptyString;

		if (m_panel)
			m_panel->CommitChanges();

		wxArrayString ar;
		for (size_t i = 0; i < p->size(); ++i)
		{
			if (pageName.IsEmpty())
			{
				if (static_cast<int>(i) >= m_specificSettingsBasePageIdx)
					ar.Add(p->at(i).GetJsonSettings());
			}
			else if (p->at(i).Name.IsSameAs(pageName, false))
			{
				return p->at(i).GetJsonSettings();
			}
		}

		wxString settings;
		for (size_t i = 0; i < ar.size(); ++i)
		{
			wxString tmp = detail::TrimCopy(ar[i]);
			if (tmp.Len() >= 2)
			{
				if (tmp.Last() == '}')
					tmp.RemoveLast();
				if (tmp[0] == '{')
					tmp.Remove(0, 1);
			}

			tmp = detail::TrimCopy(tmp);
			if (tmp.IsEmpty())
				continue;

			if (!settings.IsEmpty())
				settings << wxS(",");
			settings << wxS("\n") << tmp;
		}

		if (!settings.IsEmpty())
		{
			settings.insert(0, 1, '{');
			settings << wxS("}");
			detail::ValidateAndFormatJsonString(&settings);
		}

		return settings;
	}

	bool DataEntryDialog::SetJsonSettings(const wxString& settings, const wxString& pageName)
	{
		if (pageName.IsEmpty() && m_specificSettingsBasePageIdx == wxNOT_FOUND)
			return true;

		DataEntryPages* p = GetDataEntryPages();
		if (!p)
			return false;

		bool ok = true;
		for (size_t i = 0; i < p->size(); ++i)
		{
			if (!pageName.IsEmpty())
			{
				if (p->at(i).Name.IsSameAs(pageName, false))
					return p->at(i).SetJsonSettings(settings);
			}
			else if (static_cast<int>(i) >= m_specificSettingsBasePageIdx)
			{
				ok &= p->at(i).SetJsonSettings(settings);
			}
		}

		return ok;
	}

	bool DataEntryDialog::HasValueChanged()
	{
		if (!m_panel)
			return false;

		m_panel->CommitChanges();

		if (DataEntryPages* p = GetDataEntryPages())
		{
			for (const auto& page : *p)
			{
				if (page.HasValueChanged())
					return true;
			}
		}
		return false;
	}

	void DataEntryDialog::ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const
	{
		DataEntryPages* p = GetDataEntryPages();
		if (!p || !fn)
			return;

		for (auto& page : *p)
		{
			if (!fn(page))
				break;
		}
	}

	void DataEntryDialog::OnOkButtonClick(wxCommandEvent& WXUNUSED(event))
	{
		if (m_panel && !m_panel->ValidateItem())
			return;

		EndDialog(wxID_OK);
	}

	void DataEntryDialog::OnCancelButtonClick(wxCommandEvent& WXUNUSED(event))
	{
		if (HasValueChanged())
		{
			if (wxMessageBox(_("Discard unsaved changes?"), GetTitle(),
				wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
			{
				return;
			}
		}

		EndDialog(wxID_CANCEL);
	}

	void DataEntryDialog::OnCloseWindow(wxCloseEvent& event)
	{
		if (HasValueChanged())
		{
			if (wxMessageBox(_("Discard unsaved changes?"), GetTitle(),
				wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
			{
				event.Veto();
				return;
			}
		}

		EndDialog(wxID_CANCEL);
	}

	// ---------------------------------------------------------------------------
	// IItemManager

	IItemManager::IItemManager(void* userContext)
		: m_userContext(userContext)
	{
	}

	DataEntryItem* IItemManager::GetDataEntryItem(const wxString& itemName) const
	{
		const auto it = ItemMap.find(itemName);
		return (it != ItemMap.end()) ? it->second : nullptr;
	}

	DataEntryItem* IItemManager::FindItem(const wxString& itemName, bool requireValue,
		DataEntryPage** outPage) const
	{
		if (itemName.Contains(wxS("/")))
		{
			DataEntryItem* mapped = GetDataEntryItem(itemName);
			if (mapped && (!requireValue || mapped->HasValue()))
			{
				if (outPage)
				{
					ForEachPage([&](DataEntryPage& page)
					{
						for (auto& it : page.Items)
						{
							if (&it == mapped)
							{
								*outPage = &page;
								return false;
							}
						}
						return true;
					});
				}
				return mapped;
			}
		}

		DataEntryItem* found = nullptr;
		ForEachPage([&](DataEntryPage& page)
		{
			for (auto& it : page.Items)
			{
				if ((!requireValue || it.HasValue()) && it.Name.IsSameAs(itemName, false))
				{
					found = &it;
					if (outPage)
						*outPage = &page;
					return false;
				}
			}
			return true;
		});

		return found;
	}

	wxVariant IItemManager::GetItemValue(const wxString& itemName) const
	{
		DataEntryItem* item = FindItem(itemName, false);
		if (!item || item->Type == ItemType::Void || item->Type == ItemType::Category)
			return wxVariant();
		return item->GetItemValue();
	}
	
	bool IItemManager::SetItemValue(const wxString& itemName, const wxVariant& value) const
	{
		DataEntryPage* page = nullptr;
		DataEntryItem* item = FindItem(itemName, false, &page);
		if (!item)
			return false;

		const bool ok = item->SetItemValue(value);
		if (page)
			page->UpdateItemsState(false);
		return ok;
	}

	void IItemManager::DisableItem(const wxString& itemName, bool dis, bool unspecified)
	{
		if (DataEntryItem* item = FindItem(itemName, false))
			item->DisableItem(dis, unspecified);
	}

	void IItemManager::SetItemReadOnly(const wxString& itemName, bool ro)
	{
		if (DataEntryItem* item = FindItem(itemName, false))
			item->SetReadOnly(ro);
	}

	void IItemManager::SetAllItemsReadOnly(bool ro)
	{
		ForEachPage([ro](DataEntryPage& page)
		{
			for (auto& it : page.Items)
			{
				if (it.HasValue())
					it.SetReadOnly(ro);
			}
			return true;
		});
	}

	wxPGProperty* IItemManager::GetItemProperty(const wxString& itemName) const
	{
		DataEntryItem* item = FindItem(itemName, false);
		return item ? item->Property : nullptr;
	}
}

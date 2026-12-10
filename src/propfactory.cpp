/*-----------------------------------------------------------------------------
 | Title:       propfactory.cpp
 | Purpose:     Extensible factory and registry implementation for property types.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/propfactory.h"
#include "wxjde/dataentry.h"
#include "internal/utils.h"

namespace wxJDE
{
	PropertyTypeRegistry& PropertyTypeRegistry::Get()
	{
		static PropertyTypeRegistry instance;
		return instance;
	}

	wxString PropertyTypeRegistry::NormalizeTypeName(const wxString& typeName)
	{
		wxString norm = detail::TrimCopy(typeName).Upper();
		if (norm.EndsWith(wxS("_ITEM")))
			norm.RemoveLast(5);
		return norm;
	}

	void PropertyTypeRegistry::Register(const wxString& typeName, CustomPropertyHandler handler)
	{
		const wxString key = NormalizeTypeName(typeName);
		if (!key.IsEmpty())
			m_customHandlers[key] = std::move(handler);
	}

	bool PropertyTypeRegistry::Unregister(const wxString& typeName)
	{
		return m_customHandlers.erase(NormalizeTypeName(typeName)) > 0;
	}

	bool PropertyTypeRegistry::HasCustom(const wxString& typeName) const
	{
		return m_customHandlers.find(NormalizeTypeName(typeName)) != m_customHandlers.end();
	}

	const CustomPropertyHandler* PropertyTypeRegistry::FindCustom(const wxString& typeName) const
	{
		const auto it = m_customHandlers.find(NormalizeTypeName(typeName));
		return (it != m_customHandlers.end()) ? &it->second : nullptr;
	}

	void PropertyTypeRegistry::ClearCustom()
	{
		m_customHandlers.clear();
	}

	ItemType PropertyTypeRegistry::ResolveType(const wxString& typeName) const
	{
		const wxString norm = NormalizeTypeName(typeName);

		if (norm == wxS("VOID"))           return ItemType::Void;
		if (norm == wxS("BOOL"))           return ItemType::Bool;
		if (norm == wxS("DATE"))           return ItemType::Date;
		if (norm == wxS("DIR"))            return ItemType::Dir;
		if (norm == wxS("ENUM"))           return ItemType::Enum;
		if (norm == wxS("FLAGS"))          return ItemType::Flags;
		if (norm == wxS("FILE"))           return ItemType::File;
		if (norm == wxS("FILE_FULL_PATH")) return ItemType::FileFullPath;
		if (norm == wxS("FLOAT"))          return ItemType::Float;
		if (norm == wxS("INT"))            return ItemType::Int;
		if (norm == wxS("UINT"))           return ItemType::UInt;
		if (norm == wxS("HEX"))            return ItemType::Hex;
		if (norm == wxS("LONGSTRING"))     return ItemType::LongString;
		if (norm == wxS("MULTICHOICE"))    return ItemType::MultiChoice;
		if (norm == wxS("CHOICE"))         return ItemType::Choice;
		if (norm == wxS("CHOICE_INDEX"))   return ItemType::ChoiceIndex;
		if (norm == wxS("CATEGORY"))       return ItemType::Category;
		if (norm == wxS("STRING"))         return ItemType::String;
		if (norm == wxS("LABEL"))          return ItemType::Label;
		if (norm == wxS("MAIL"))           return ItemType::Mail;
		if (norm == wxS("NETADDR"))        return ItemType::NetAddr;
		if (norm == wxS("NETADDRP"))       return ItemType::NetAddrPort;
		if (norm == wxS("PASSWORD"))       return ItemType::Password;
		if (norm == wxS("HYPERLINK") || norm == wxS("DOC_VIEWER"))
    		return ItemType::Hyperlink;

		if (HasCustom(norm))
			return ItemType::Custom;

		return ItemType::Unknown;
	}

	wxString PropertyTypeRegistry::TypeToString(ItemType type)
	{
		switch (type)
		{
			case ItemType::Void:         return wxS("VOID");
			case ItemType::Bool:         return wxS("BOOL");
			case ItemType::Date:         return wxS("DATE");
			case ItemType::Dir:          return wxS("DIR");
			case ItemType::Enum:         return wxS("ENUM");
			case ItemType::Flags:        return wxS("FLAGS");
			case ItemType::File:         return wxS("FILE");
			case ItemType::FileFullPath: return wxS("FILE_FULL_PATH");
			case ItemType::Float:        return wxS("FLOAT");
			case ItemType::Int:          return wxS("INT");
			case ItemType::UInt:         return wxS("UINT");
			case ItemType::Hex:          return wxS("HEX");
			case ItemType::LongString:   return wxS("LONGSTRING");
			case ItemType::MultiChoice:  return wxS("MULTICHOICE");
			case ItemType::Choice:       return wxS("CHOICE");
			case ItemType::ChoiceIndex:  return wxS("CHOICE_INDEX");
			case ItemType::Category:     return wxS("CATEGORY");
			case ItemType::String:       return wxS("STRING");
			case ItemType::Label:        return wxS("LABEL");
			case ItemType::Mail:         return wxS("MAIL");
			case ItemType::NetAddr:      return wxS("NETADDR");
			case ItemType::NetAddrPort:  return wxS("NETADDRP");
			case ItemType::Password:     return wxS("PASSWORD");
			case ItemType::Hyperlink:    return wxS("HYPERLINK");
			case ItemType::Custom:       return wxS("CUSTOM");
			case ItemType::Unknown:
			default:                     return wxS("UNKNOWN");
		}
	}
}

/*-----------------------------------------------------------------------------
 | Title:       propfactory.h
 | Purpose:     Extensible factory and registry for property types.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#include <functional>
#include <unordered_map>

#include <wx/string.h>
#include <wx/variant.h>
#include <json/json.h>
#include "wxjde/export.h"

class wxPGProperty;
class wxPropertyGridPage;

namespace wxJDE
{
	class DataEntryItem;

	/**
	 * @brief Built-in property item types supported natively by wxJsonDataEntry.
	 */
	enum class ItemType
	{
		Unknown = -1,      ///< Unrecognized item type.
		Void = 0,          ///< Placeholder / non-value item.
		Bool,              ///< Boolean checkbox item.
		Date,              ///< Calendar date item (ISO YYYY-MM-DD in JSON).
		Dir,               ///< Directory selector item.
		Enum,              ///< Enumeration dropdown item (serialized as integer index).
		Flags,             ///< Bitmask flags item (serialized as integer mask).
		File,              ///< File selector item (filename/relative display).
		FileFullPath,      ///< File selector item displaying full path.
		Float,             ///< Floating-point numeric item.
		Int,               ///< Signed integer item.
		UInt,              ///< Unsigned integer item.
		Hex,               ///< Hexadecimal string/number item.
		LongString,        ///< Multiline text string item.
		MultiChoice,       ///< Multiple-choice list item.
		Choice,            ///< Dropdown choice item (serialized as selected text or numeric value).
		ChoiceIndex,       ///< Dropdown choice item (serialized as 0-based selection index).
		Category,          ///< Visual category/group header in the property grid.
		String,            ///< Single-line text string item.
		Label,             ///< Identifier/label string item (restricted character set).
		Mail,              ///< Email address (or ';' separated list) item.
		NetAddr,           ///< Hostname, IPv4/IPv6, optional port, or URL item.
		NetAddrPort,       ///< Hostname, IPv4/IPv6, or URL requiring a port.
		Password,          ///< Masked password string item.
		Hyperlink,		   ///< Hyperlink item (clickable URL).
		Custom             ///< User-registered custom property type.
	};

	/**
	 * @brief Descriptor defining creation, serialization and validation hooks for a custom property type.
	 */
	struct CustomPropertyHandler
	{
		/// @brief Whether the item holds a persistent value (false for decorative/category items).
		bool hasValue = true;
		/// @brief Whether JSON min/max bounds should be parsed as numbers.
		bool isNumeric = false;
		/// @brief Whether JSON min/max bounds should be parsed as floating-point values.
		bool isFloat = false;
		/// @brief Whether the JSON "items" field should be split into DataEntryItem::Items.
		bool isOptions = false;
		/// @brief Whether JSON "max" represents maximum string length.
		bool isString = false;

		/**
		 * @brief Creates the wxPGProperty instance for this item (without appending it to the grid;
		 *        returning nullptr skips grid insertion).
		 */
		using CreateFn = std::function<wxPGProperty*(
			wxPropertyGridPage* grid,
			wxPGProperty* category,
			DataEntryItem& item,
			const wxString& fullName)>;

		/**
		 * @brief Optional hook invoked after the property has been appended to the grid.
		 */
		using PostAppendFn = std::function<void(
			wxPropertyGridPage* grid,
			wxPGProperty* prop,
			DataEntryItem& item)>;

		/**
		 * @brief Sets the wxPGProperty value from a wxVariant. Return true if handled.
		 */
		using SetValueFn = std::function<bool(DataEntryItem& item, const wxVariant& value)>;

		/**
		 * @brief Reads the current value from wxPGProperty as a wxVariant.
		 */
		using GetValueFn = std::function<wxVariant(const DataEntryItem& item)>;

		/**
		 * @brief Serializes the item's wxVariant value into a Json::Value.
		 */
		using ToJsonFn = std::function<Json::Value(const DataEntryItem& item, const wxVariant& value)>;

		/**
		 * @brief Deserializes a Json::Value into a wxVariant. Returns false and sets errMsg on type error.
		 */
		using FromJsonFn = std::function<bool(
			const DataEntryItem& item,
			const Json::Value& jsonVal,
			wxVariant& outVal,
			wxString* errMsg)>;

		/**
		 * @brief Validates the candidate value. Returns false and sets errMsg if invalid.
		 */
		using ValidateFn = std::function<bool(
			const DataEntryItem& item,
			const wxVariant& value,
			wxString* errMsg)>;

		CreateFn onCreate;
		PostAppendFn onPostAppend;
		SetValueFn onSetValue;
		GetValueFn onGetValue;
		ToJsonFn onToJson;
		FromJsonFn onFromJson;
		ValidateFn onValidate;
	};

	/**
	 * @brief Singleton registry mapping property type names to built-in enums or custom handlers.
	 */
	class WXJDE_API PropertyTypeRegistry
	{
	public:
		/**
		 * @brief Returns the global PropertyTypeRegistry instance.
		 */
		static PropertyTypeRegistry& Get();

		/**
		 * @brief Registers (or replaces) a custom property type handler.
		 * @param typeName Type identifier (e.g. "CRONTIME" or "CRONTIME_ITEM"; case-insensitive).
		 * @param handler Callback descriptor implementing creation, serialization, and validation.
		 */
		void Register(const wxString& typeName, CustomPropertyHandler handler);

		/**
		 * @brief Unregisters a previously registered custom property type.
		 * @param typeName Type identifier to remove.
		 * @return true if the type was found and removed, false otherwise.
		 */
		bool Unregister(const wxString& typeName);

		/**
		 * @brief Checks whether a custom property type with the given name is registered.
		 */
		bool HasCustom(const wxString& typeName) const;

		/**
		 * @brief Finds the custom handler associated with the given type name, or nullptr if not found.
		 */
		const CustomPropertyHandler* FindCustom(const wxString& typeName) const;

		/**
		 * @brief Removes all registered custom property types.
		 */
		void ClearCustom();

		/**
		 * @brief Normalizes a type string (trimmed, uppercase, without trailing "_ITEM").
		 */
		static wxString NormalizeTypeName(const wxString& typeName);

		/**
		 * @brief Maps a JSON type name to a built-in ItemType (or ItemType::Custom if registered).
		 */
		ItemType ResolveType(const wxString& typeName) const;

		/**
		 * @brief Converts a built-in ItemType to its canonical string name.
		 */
		static wxString TypeToString(ItemType type);

	private:
		PropertyTypeRegistry() = default;
		std::unordered_map<wxString, CustomPropertyHandler> m_customHandlers;
	};
}

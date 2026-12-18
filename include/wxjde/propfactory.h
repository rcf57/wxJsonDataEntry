/**
 * @file propfactory.h
 * @brief Property type definitions and extensible property-handler registry.
 * @details Describes built-in item types and the callback contract used to add
 *          custom property types, including creation, value conversion,
 *          serialization and validation.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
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
	 * @brief Descriptor defining the behavior of a custom property type.
	 * @details The callbacks form the integration contract between a custom item
	 *          type and wxJsonDataEntry. Depending on the item, callbacks may be
	 *          left empty; the factory uses the available handlers when creating
	 *          properties, transferring values and converting JSON.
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
		 * @brief Creates the wxPropertyGrid property for a custom item.
		 * @details The returned property is not appended to the grid by this callback.
		 *          Returning @c nullptr skips insertion of the item into the grid.
		 * @param grid Property-grid page that will host the property.
		 * @param category Parent category property, if applicable.
		 * @param item Item metadata and runtime state.
		 * @param fullName Fully qualified property name used by the grid.
		 * @return Newly created property, or @c nullptr to omit it.
		 */
		using CreateFn = std::function<wxPGProperty*(
			wxPropertyGridPage* grid,
			wxPGProperty* category,
			DataEntryItem& item,
			const wxString& fullName)>;

		/**
		 * @brief Optional hook invoked after the property has been appended to the grid.
		 * @param grid Grid page containing the appended property.
		 * @param prop Property that was appended.
		 * @param item Corresponding item metadata.
		 */
		using PostAppendFn = std::function<void(
			wxPropertyGridPage* grid,
			wxPGProperty* prop,
			DataEntryItem& item)>;

		/**
		 * @brief Applies a wxVariant value to a custom item.
		 * @param item Item whose value is being changed.
		 * @param value Value to apply.
		 * @return @c true if the callback handled the assignment.
		 */
		using SetValueFn = std::function<bool(DataEntryItem& item, const wxVariant& value)>;

		/**
		 * @brief Reads the current value of a custom item.
		 * @param item Item whose current value is requested.
		 * @return Current value represented as a wxVariant.
		 */
		using GetValueFn = std::function<wxVariant(const DataEntryItem& item)>;

		/**
		 * @brief Converts an item's value to JSON.
		 * @param item Item being serialized.
		 * @param value Value to convert.
		 * @return JSON representation of the value.
		 */
		using ToJsonFn = std::function<Json::Value(const DataEntryItem& item, const wxVariant& value)>;

		/**
		 * @brief Converts a JSON value to the wxVariant representation used by an item.
		 * @param item Item receiving the value.
		 * @param jsonVal Source JSON value.
		 * @param outVal Output variant receiving the converted value.
		 * @param errMsg Optional output receiving a conversion error description.
		 * @return @c true if conversion succeeds; otherwise @c false.
		 */
		using FromJsonFn = std::function<bool(
			const DataEntryItem& item,
			const Json::Value& jsonVal,
			wxVariant& outVal,
			wxString* errMsg)>;

		/**
		 * @brief Validates a candidate value for a custom item.
		 * @param item Item whose value is being validated.
		 * @param value Candidate value.
		 * @param errMsg Optional output receiving a validation error description.
		 * @return @c true if the value is valid; otherwise @c false.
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
		 * @brief Checks whether a custom property type is registered.
		 * @param typeName Type identifier to look up.
		 * @return @c true if a custom handler is registered for the type.
		 */
		bool HasCustom(const wxString& typeName) const;

		/**
		 * @brief Finds the handler registered for a custom property type.
		 * @param typeName Type identifier to look up.
		 * @return Pointer to the registered handler, or @c nullptr if not found.
		 */
		const CustomPropertyHandler* FindCustom(const wxString& typeName) const;

		/**
		 * @brief Removes all registered custom property types.
		 */
		void ClearCustom();

		/**
		 * @brief Normalizes a property type identifier.
		 * @details Trims whitespace, converts the name to uppercase and removes a
		 *          trailing @c _ITEM suffix when present.
		 * @param typeName Type identifier to normalize.
		 * @return Normalized type identifier.
		 */
		static wxString NormalizeTypeName(const wxString& typeName);

		/**
		 * @brief Resolves a schema type name to an ItemType.
		 * @param typeName Type identifier read from the JSON schema.
		 * @return Matching built-in type, @ref ItemType::Custom for a registered
		 *         custom type, or @ref ItemType::Unknown when it cannot be resolved.
		 */
		ItemType ResolveType(const wxString& typeName) const;

		/**
		 * @brief Converts an ItemType to its canonical type name.
		 * @param type Item type to convert.
		 * @return Canonical type name.
		 */
		static wxString TypeToString(ItemType type);

	private:
		PropertyTypeRegistry() = default;
		std::unordered_map<wxString, CustomPropertyHandler> m_customHandlers;
	};
}

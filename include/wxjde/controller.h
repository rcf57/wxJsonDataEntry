/**
 * @file controller.h
 * @brief Controller hooks for validation and interaction with data-entry views.
 * @details Provides the base controller used by dialogs, panels and wizards to
 *          initialize fields, validate values and receive change notifications.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
 */
#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include <wx/string.h>
#include <wx/variant.h>
#include "wxjde/export.h"

class wxPropertyGridEvent;

namespace wxJDE
{
	class IItemManager;
	class DataEntryItem;
	class DataEntryPage;

	using DataEntryItems = std::vector<DataEntryItem>;
	using DataEntryPages = std::vector<DataEntryPage>;
	using DataEntryItemMap = std::unordered_map<wxString, DataEntryItem*>;

	/**
	 * @brief Base controller handling validation, initialization, and change notifications
	 *        for JSON-driven property pages.
	 *
	 * Derive from this class to add custom cross-field validation, populate dynamic fields
	 * on initialization, or react to property modifications.
	 */
	class WXJDE_API DataEntryController
	{
		friend class DataEntryPanel;
		friend class DataEntryWizardPage;

	public:
		/**
		 * @brief Default constructor.
		 */
		DataEntryController();

		/**
		 * @brief Virtual destructor.
		 */
		virtual ~DataEntryController() = default;

		/**
		 * @brief Performs built-in and registered custom validation on an item.
		 * @details This static helper evaluates the validation rules associated with
		 *          the item's type and metadata. It does not invoke a derived
		 *          controller's @ref ValidateItem() override.
		 * @param item The item definition and current property binding.
		 * @param optValue Candidate value to validate.
		 * @param errMsg Optional output receiving a human-readable validation error message.
		 * @return true if valid, false otherwise.
		 */
		static bool ItemValidation(const DataEntryItem& item,
			const wxVariant& optValue = wxVariant(),
			wxString* errMsg = nullptr);

		/**
		 * @brief Validates a single item. Override to add domain-specific validation rules.
		 * @param item The item to validate.
		 * @param optValue Candidate value to validate.
		 * @return true if valid, false otherwise (call SetValidationError() to report reason).
		 */
		virtual bool ValidateItem(const DataEntryItem& item,
			const wxVariant& optValue = wxVariant()) const;

		/**
		 * @brief Optional collection-level validation hook.
		 * @details Called by the hosting interface to allow validation involving
		 *          multiple pages, after individual item validation has been performed.
		 *          The default implementation accepts the collection.
		 * @param pages Pointer to the collection of pages.
		 * @return true if valid, false otherwise.
		 */
		virtual bool ValidateItem(DataEntryPages* pages) const
		{
			(void)pages;
			return true;
		}

		/**
		 * @brief Called after a property value has been validated and committed.
		 * @param item The updated item.
		 * @param newValue The new value assigned to the item.
		 */
		virtual void OnItemUpdated(const DataEntryItem& item,
			const wxVariant& newValue) const
		{
			(void)item;
			(void)newValue;
		}

		/**
		 * @brief Called once UI controls are built so the controller can populate initial values
		 *        or adjust read-only/disabled states.
		 * @param itemManager The owning dialog or wizard manager interface.
		 */
		virtual void InitializeEntryFields(IItemManager* itemManager) const
		{
			(void)itemManager;
		}

		/**
		 * @brief Returns the last validation error message set via SetValidationError().
		 */
		const wxString& GetValidationError() const
		{
			return m_lastValidationError;
		}

		/**
		 * @brief Clears any stored validation error message.
		 */
		void ClearValidationError() const
		{
			m_lastValidationError.Clear();
		}

		/**
		 * @brief Attempts to cast this controller to a derived controller type.
		 * @tparam T Requested derived controller type.
		 * @return Pointer to the requested type, or @c nullptr if the cast fails.
		 */
		template <typename T>
		T* As()
		{
			return dynamic_cast<T*>(this);
		}

		/**
		 * @brief Const overload of As().
		 * @tparam T Requested derived controller type.
		 * @return Const pointer to the requested type, or @c nullptr if the cast fails.
		 */
		template <typename T>
		const T* As() const
		{
			return dynamic_cast<const T*>(this);
		}

	protected:
		/**
		 * @brief Stores the reason for the most recent validation failure.
		 * @param msg Human-readable message returned by @ref GetValidationError().
		 */
		void SetValidationError(const wxString& msg) const
		{
			m_lastValidationError = msg;
		}

		/// @brief Non-owning pointer to the item manager currently invoking this controller.
		mutable IItemManager* m_itemManager = nullptr;
		/// @brief Last validation error reported through SetValidationError().
		mutable wxString m_lastValidationError;

	private:
		/// @brief Handles a property-grid value-changing event before the value is committed.
		void OnPropertyChanging(wxPropertyGridEvent& event);
		/// @brief Handles a property-grid value-changed event after the value is committed.
		void OnPropertyChanged(wxPropertyGridEvent& event);
	};

	/// @brief Shared pointer handle to a DataEntryController.
	using DataEntryControllerHandle = std::shared_ptr<DataEntryController>;
}

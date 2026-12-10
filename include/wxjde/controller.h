/*-----------------------------------------------------------------------------
 | Title:       controller.h
 | Purpose:     Defines the base controller for property validation and
 |              interaction in dialogs, panels and wizards.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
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
		 * @brief Performs built-in (and custom-registered) validation on a single item.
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
		 * @brief Optional page-level validation hook across all pages.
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
		 * @brief Safe dynamic cast helper to a derived controller type.
		 */
		template <typename T>
		T* As()
		{
			return dynamic_cast<T*>(this);
		}

		/**
		 * @brief Const overload of As<T>().
		 */
		template <typename T>
		const T* As() const
		{
			return dynamic_cast<const T*>(this);
		}

	protected:
		/**
		 * @brief Stores an error message to be displayed by the dialog or wizard on failure.
		 */
		void SetValidationError(const wxString& msg) const
		{
			m_lastValidationError = msg;
		}

		mutable IItemManager* m_itemManager = nullptr;
		mutable wxString m_lastValidationError;

	private:
		void OnPropertyChanging(wxPropertyGridEvent& event);
		void OnPropertyChanged(wxPropertyGridEvent& event);
	};

	/// @brief Shared pointer handle to a DataEntryController.
	using DataEntryControllerHandle = std::shared_ptr<DataEntryController>;
}

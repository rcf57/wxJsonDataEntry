/**
 * @file wizard.h
 * @brief Multi-step wxWizard implementation driven by JSON settings schemas.
 * @details Provides basic and specific settings pages, supports application-
 *          supplied wizard pages, validates page transitions and serializes
 *          wizard settings.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
 */
#pragma once

#include <wx/vector.h>
#include <wx/wizard.h>
#include "wxjde/export.h"
#include "wxjde/dataentry.h"

namespace wxJDE
{
	using DataEntryWizardPageArray = wxVector<DataEntryWizardPage*>;
	using WizardPagesArray = wxVector<wxWizardPageSimple*>;

	/**
	 * @brief Wizard dialog supporting multi-step JSON-defined property pages, dynamic
	 *        specific page insertion, validation on page transitions/finish, and persistence.
	 */
	class WXJDE_API DataEntryWizard : public wxWizard, public IItemManager
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Default constructor for two-step creation.
		 */
		DataEntryWizard() = default;

		/**
		 * @brief Constructs a DataEntryWizard.
		 * @param controller Optional controller for validation and initialization hooks.
		 * @param parent Parent window.
		 * @param id Window identifier.
		 * @param title Wizard title.
		 * @param pos Initial window position.
		 * @param style wxWizard dialog style flags.
		 * @param userContext Optional user context pointer passed to MacroRegistry callbacks.
		 */
		DataEntryWizard(DataEntryControllerHandle controller,
			wxWindow* parent,
			wxWindowID id = wxID_ANY,
			const wxString& title = wxEmptyString,
			const wxPoint& pos = wxDefaultPosition,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Destructor.
		 */
		~DataEntryWizard() override;

		/**
		 * @brief Returns IM_WIZARD.
		 */
		int GetType() const override
		{
			return IM_WIZARD;
		}

		/**
		 * @brief Runs the modal wizard starting from the first registered page.
		 * @return true if the user completed the wizard via Finish, false if cancelled.
		 */
		bool Run();

		/**
		 * @brief Returns the number of basic settings wizard pages.
		 * @return Number of currently registered basic pages.
		 */
		size_t GetBasicDataPageCount() const
		{
			return m_basicSettings.size();
		}

		/**
		 * @brief Returns a basic settings page by index.
		 * @param idx Zero-based page index.
		 * @return Page pointer, or @c nullptr if the index is out of range.
		 */
		DataEntryWizardPage* GetBasicData(size_t idx = 0) const
		{
			return (idx < m_basicSettings.size()) ? m_basicSettings[idx] : nullptr;
		}

		/**
		 * @brief Returns the number of specific settings wizard pages.
		 * @return Number of currently registered specific pages.
		 */
		size_t GetSpecificDataPageCount() const
		{
			return m_specificSettings.size();
		}

		/**
		 * @brief Returns a specific settings page by index.
		 * @param idx Zero-based page index.
		 * @return Page pointer, or @c nullptr if the index is out of range.
		 */
		DataEntryWizardPage* GetSpecificData(size_t idx = 0) const
		{
			return (idx < m_specificSettings.size()) ? m_specificSettings[idx] : nullptr;
		}

		/**
		 * @brief Serializes wizard settings to a JSON string.
		 * @param pageName Optional page name; if empty, serializes all specific settings pages.
		 * @return JSON representation of the selected settings.
		 */
		wxString GetJsonSettings(const wxString& pageName = wxEmptyString) const override;

		/**
		 * @brief Populates wizard pages from a JSON settings string.
		 * @param settings JSON object containing saved settings.
		 * @param pageName Optional page name; if empty, applies to all specific pages.
		 * @return @c true if the settings were parsed and applied successfully;
		 *         otherwise @c false.
		 */
		bool SetJsonSettings(const wxString& settings, const wxString& pageName = wxEmptyString);

		/**
		 * @brief Assigns a persistence name and sizes the wizard for its first page.
		 * @details The name is independent of the displayed title and is used by the
		 *          wizard's persistence mechanism.
		 * @param name Stable name used to identify the wizard's persisted state.
		 */
		void SetPersistentName(const wxString& name);

		/**
		 * @brief Replaces the basic wizard pages using a registered settings schema.
		 * @param settingsName Name of the definition in @ref SettingsRegistry.
		 * @return @c true if the pages were created successfully.
		 */
		bool AddBasicSettingsPage(const wxString& settingsName);

		/**
		 * @brief Replaces the basic wizard pages using a JSON schema string.
		 * @param json JSON settings schema.
		 * @return @c true if the pages were created successfully.
		 */
		bool AddBasicSettingsJson(const wxString& json);

		/**
		 * @brief Replaces the basic wizard pages by loading a JSON schema file.
		 * @param filePath Path to the JSON settings schema.
		 * @return @c true if the file was loaded and the pages were created successfully.
		 */
		bool AddBasicSettingsFile(const wxString& filePath);

		/**
		 * @brief Replaces the specific wizard pages using a registered settings schema.
		 * @param settingsName Name of the definition in @ref SettingsRegistry.
		 * @return @c true if the pages were created successfully.
		 */
		bool AddSpecificSettingsPage(const wxString& settingsName);

		/**
		 * @brief Replaces the specific wizard pages using a JSON schema string.
		 * @param json JSON settings schema.
		 * @return @c true if the pages were created successfully.
		 */
		bool AddSpecificSettingsJson(const wxString& json);

		/**
		 * @brief Replaces the specific wizard pages by loading a JSON schema file.
		 * @param filePath Path to the JSON settings schema.
		 * @return @c true if the file was loaded and the pages were created successfully.
		 */
		bool AddSpecificSettingsFile(const wxString& filePath);

		/**
		 * @brief Inserts an application-defined page into the wizard sequence.
		 * @details The page can be placed before or between JSON-generated pages;
		 *          navigation links are updated after insertion.
		 * @param page Page to insert. Its lifetime is managed by the wizard sequence.
		 */
		void AddCustomPage(wxWizardPageSimple* page);

		/**
		 * @brief Removes and destroys all basic settings pages.
		 */
		void ClearBasicSettings();

		/**
		 * @brief Removes and destroys all specific settings pages.
		 */
		void ClearSpecificSettings();

	protected:
		/// @brief Iterates over all pages managed by the wizard.
		/// @param fn Callback invoked for each page; return @c false to stop iteration.
		void ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const override;

		/**
		 * @brief Rebuilds the previous/next links across the registered wizard pages.
		 */
		void FixPageSequence();

		/**
		 * @brief Validates the current page before allowing forward navigation.
		 * @param event Wizard page-changing event; may be vetoed when validation fails.
		 * @return @c true if navigation is allowed; otherwise @c false.
		 */
		bool ValidatePage(wxWizardEvent& event) const;

		/**
		 * @brief Overridable handler for EVT_WIZARD_PAGE_CHANGING.
		 * @param event Event describing the requested page transition.
		 */
		virtual void OnWizardPageChanging(wxWizardEvent& event);

		WizardPagesArray m_pages;
		DataEntryWizardPageArray m_basicSettings;
		wxString m_prevSettingsName;
		DataEntryWizardPageArray m_specificSettings;
		DataEntryControllerHandle m_controller;

	private:
		/// @brief Returns the index of a page in the current wizard sequence.
		int GetPageIndex(const wxWizardPageSimple* page) const;
		/// @brief Updates the minimum size of the wizard page area after page insertion.
		void UpdateWizardPageAreaMinSize(const DataEntryWizardPageArray& newPages);

		/// @brief Handles successful completion of the wizard.
		void OnWizardFinished(wxWizardEvent& event);
		/// @brief Handles notification that the current wizard page has changed.
		void OnWizardPageChanged(wxWizardEvent& event);
		/// @brief Handles wizard resize events.
		void OnResize(wxSizeEvent& event);
		/// @brief Handles initialization of the wizard dialog.
		void OnInitDialog(wxInitDialogEvent& event);

		bool m_persistenceRestored = false;
	};
}

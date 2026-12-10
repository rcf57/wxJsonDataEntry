/*-----------------------------------------------------------------------------
 | Title:       wizard.h
 | Purpose:     Generic JSON-driven wxWizard base class.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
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
		 */
		size_t GetBasicDataPageCount() const
		{
			return m_basicSettings.size();
		}

		/**
		 * @brief Returns the basic DataEntryWizardPage at the specified index, or nullptr.
		 */
		DataEntryWizardPage* GetBasicData(size_t idx = 0) const
		{
			return (idx < m_basicSettings.size()) ? m_basicSettings[idx] : nullptr;
		}

		/**
		 * @brief Returns the number of specific settings wizard pages.
		 */
		size_t GetSpecificDataPageCount() const
		{
			return m_specificSettings.size();
		}

		/**
		 * @brief Returns the specific DataEntryWizardPage at the specified index, or nullptr.
		 */
		DataEntryWizardPage* GetSpecificData(size_t idx = 0) const
		{
			return (idx < m_specificSettings.size()) ? m_specificSettings[idx] : nullptr;
		}

		/**
		 * @brief Serializes settings to a JSON string.
		 * @param pageName Optional page name; if empty, serializes all specific settings pages.
		 */
		wxString GetJsonSettings(const wxString& pageName = wxEmptyString) const override;

		/**
		 * @brief Populates wizard pages from a JSON settings string.
		 * @param settings JSON object containing saved settings.
		 * @param pageName Optional page name; if empty, applies to all specific pages.
		 * @return true if applied successfully.
		 */
		bool SetJsonSettings(const wxString& settings, const wxString& pageName = wxEmptyString);

		/**
		 * @brief Assigns a language-independent persistence name and fits the wizard to its first page.
		 */
		void SetPersistentName(const wxString& name);

		/**
		 * @brief Replaces basic settings pages using a schema registered in SettingsRegistry.
		 */
		bool AddBasicSettingsPage(const wxString& settingsName);

		/**
		 * @brief Replaces basic settings pages using a raw JSON schema string.
		 */
		bool AddBasicSettingsJson(const wxString& json);

		/**
		 * @brief Replaces basic settings pages by loading a JSON schema file.
		 */
		bool AddBasicSettingsFile(const wxString& filePath);

		/**
		 * @brief Replaces specific settings pages using a schema registered in SettingsRegistry.
		 */
		bool AddSpecificSettingsPage(const wxString& settingsName);

		/**
		 * @brief Replaces specific settings pages using a raw JSON schema string.
		 */
		bool AddSpecificSettingsJson(const wxString& json);

		/**
		 * @brief Replaces specific settings pages by loading a JSON schema file.
		 */
		bool AddSpecificSettingsFile(const wxString& filePath);

		/**
		 * @brief Appends a custom wxWizardPageSimple (e.g. a selection list page) before or between
		 *        JSON-generated pages and updates page linking.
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
		void ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const override;

		/**
		 * @brief Rebuilds Prev/Next pointers across m_pages.
		 */
		void FixPageSequence();

		/**
		 * @brief Validates the current page when moving forward in the wizard.
		 */
		bool ValidatePage(wxWizardEvent& event) const;

		/**
		 * @brief Overridable hook invoked on EVT_WIZARD_PAGE_CHANGING.
		 */
		virtual void OnWizardPageChanging(wxWizardEvent& event);

		WizardPagesArray m_pages;
		DataEntryWizardPageArray m_basicSettings;
		wxString m_prevSettingsName;
		DataEntryWizardPageArray m_specificSettings;
		DataEntryControllerHandle m_controller;

	private:
		int GetPageIndex(const wxWizardPageSimple* page) const;
		void UpdateWizardPageAreaMinSize(const DataEntryWizardPageArray& newPages);

		void OnWizardFinished(wxWizardEvent& event);
		void OnWizardPageChanged(wxWizardEvent& event);
		void OnResize(wxSizeEvent& event);
		void OnInitDialog(wxInitDialogEvent& event);

		bool m_persistenceRestored = false;
	};
}

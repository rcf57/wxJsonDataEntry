/*-----------------------------------------------------------------------------
 | Title:       dataentry.h
 | Purpose:     Core data entry model, panel, and dialog classes.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#pragma once

#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include <wx/arrstr.h>
#include <wx/clntdata.h>
#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/propgrid/propgrid.h>
#include <wx/string.h>
#include <wx/treebook.h>
#include <wx/variant.h>
#include <wx/wizard.h>

#include "wxjde/export.h"
#include "wxjde/controller.h"
#include "wxjde/propfactory.h"

class wxPropertyGridEvent;
class wxTreebookEvent;

namespace wxJDE
{
	class DataEntryItem;
	class DataEntryPage;
	class DataEntryPanel;
	class DataEntryWizardPage;

	/**
	 * @brief Common interface for managing data entry items, values, states, and JSON serialization
	 *        across dialogs and wizards.
	 */
	class WXJDE_API IItemManager
	{
	public:
		/// @brief Callback signature for custom page-change validation.
		using ValidationCallback = std::function<bool(IItemManager*)>;

		/**
		 * @brief Manager container types.
		 */
		enum ManagerType
		{
			IM_UNKNOWN = -1, ///< Unknown manager type.
			IM_DIALOG = 1,   ///< Dialog-based item manager.
			IM_WIZARD = 2    ///< Wizard-based item manager.
		};

		/**
		 * @brief Constructs an IItemManager with an optional opaque user context pointer.
		 * @param userContext Optional user-defined pointer forwarded to macro expanders.
		 */
		explicit IItemManager(void* userContext = nullptr);

		/**
		 * @brief Virtual destructor.
		 */
		virtual ~IItemManager() = default;

		/**
		 * @brief Serializes settings to a JSON string.
		 * @param pageName Optional page name to serialize; if empty, serializes target pages.
		 * @return JSON string representation of the settings.
		 */
		virtual wxString GetJsonSettings(const wxString& pageName = wxEmptyString) const = 0;

		/**
		 * @brief Returns the type identifier of this manager (IM_DIALOG or IM_WIZARD).
		 */
		virtual int GetType() const = 0;

		/**
		 * @brief Retrieves the current value of an item by name ("item" or "page/item").
		 * @param itemName Name or full path of the item.
		 * @return The item's value, or a null wxVariant if not found.
		 */
		wxVariant GetItemValue(const wxString& itemName) const;

		/**
		 * @brief Retrieves the underlying wxPGProperty associated with an item.
		 * @param itemName Name or full path of the item.
		 * @return Pointer to wxPGProperty, or nullptr if not found.
		 */
		wxPGProperty* GetItemProperty(const wxString& itemName) const;

		/**
		 * @brief Enables or disables an item in the property grid.
		 * @param itemName Name or full path of the item.
		 * @param dis true to disable, false to enable.
		 * @param unspecified If true, clears the property value to unspecified.
		 */
		void DisableItem(const wxString& itemName, bool dis = true, bool unspecified = false);

		/**
		 * @brief Sets the value of an item and updates dependent disable_if states.
		 * @param itemName Name or full path of the item.
		 * @param value New value to assign.
		 * @return true if the item was found and updated, false otherwise.
		 */
		bool SetItemValue(const wxString& itemName, const wxVariant& value) const;

		/**
		 * @brief Sets the read-only state of a single item.
		 * @param itemName Name or full path of the item.
		 * @param ro true for read-only, false for editable.
		 */
		void SetItemReadOnly(const wxString& itemName, bool ro = true);

		/**
		 * @brief Sets the read-only state for all value-bearing items managed by this instance.
		 * @param ro true for read-only, false for editable.
		 */
		void SetAllItemsReadOnly(bool ro = true);

		/**
		 * @brief Returns the optional user context pointer passed at construction.
		 */
		void* GetUserContext() const
		{
			return m_userContext;
		}

		/**
		 * @brief Updates the optional user context pointer.
		 */
		void SetUserContext(void* userContext)
		{
			m_userContext = userContext;
		}

		/**
		 * @brief Sets a custom validation callback executed by ValidateItem().
		 */
		void SetValidationCallback(ValidationCallback callback)
		{
			m_validationCallback = std::move(callback);
		}

		/**
		 * @brief Runs the custom validation callback if set.
		 * @return true if validation passes or no callback is registered.
		 */
		bool ValidateItem()
		{
			if (!m_validationCallback)
				return true;
			return m_validationCallback(this);
		}

		/**
		 * @brief Looks up a DataEntryItem directly by its full map key ("page/item").
		 */
		DataEntryItem* GetDataEntryItem(const wxString& itemName) const;

		/// @brief Map from full property path ("page/item") to DataEntryItem pointer.
		DataEntryItemMap DataEntryItemMap;

		/**
		 * @brief Safe dynamic cast helper to a derived manager class.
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
		 * @brief Iterates over all managed DataEntryPage objects until fn returns false.
		 */
		virtual void ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const = 0;

		/**
		 * @brief Searches for an item by "page/item" path or bare item name.
		 */
		DataEntryItem* FindItem(const wxString& itemName, bool requireValue = false,
			DataEntryPage** outPage = nullptr) const;

	private:
		ValidationCallback m_validationCallback;
		void* m_userContext = nullptr;
	};

	/**
	 * @brief Represents a single configurable property parsed from a JSON settings schema.
	 */
	class WXJDE_API DataEntryItem : public wxClientDataContainer
	{
	public:
		/**
		 * @brief Default constructor.
		 */
		DataEntryItem();

		/**
		 * @brief Constructs a DataEntryItem from parsed metadata.
		 * @param name Property identifier within its page.
		 * @param type Resolved ItemType enum value.
		 * @param typeName Canonical normalized type name (used for custom types).
		 * @param defaultValue Default value (string or null).
		 * @param prompt Display label in the property grid.
		 * @param help Tooltip/description help text.
		 * @param required Whether the property must be non-empty.
		 */
		DataEntryItem(const wxString& name, ItemType type, const wxString& typeName,
			const wxString& defaultValue, const wxString& prompt, const wxString& help,
			bool required = false);

		/**
		 * @brief Copy constructor.
		 */
		DataEntryItem(const DataEntryItem& other);

		/**
		 * @brief Copy assignment operator.
		 */
		DataEntryItem& operator=(const DataEntryItem& other);

		/**
		 * @brief Destructor.
		 */
		~DataEntryItem() override = default;

		/**
		 * @brief Returns true if this item holds a configurable value (not Void or Category).
		 */
		bool HasValue() const;

		/**
		 * @brief Returns true if this item represents a numeric type.
		 */
		bool IsNumber() const;

		/**
		 * @brief Returns true if this item represents a floating-point type.
		 */
		bool IsFloat() const;

		/**
		 * @brief Returns true if this item selects from a list of options.
		 */
		bool IsOptions() const;

		/**
		 * @brief Returns true if this item represents a string-based type supporting max length.
		 */
		bool IsString() const;

		/**
		 * @brief Evaluates the disable_if expression and enables/disables the wxPGProperty accordingly.
		 */
		void EvaluateDisableCondition(bool restoreDefault = true);

		/**
		 * @brief Sets the value of the bound wxPGProperty.
		 * @param value Value to assign.
		 * @param updateInitial If true, updates the baseline used by HasValueChanged().
		 * @return true if the value was applied successfully.
		 */
		bool SetItemValue(const wxVariant& value, bool updateInitial = true);

		/**
		 * @brief Synchronizes the baseline value used for dirty-tracking with the current property value.
		 */
		void SyncInitialValue();

		/**
		 * @brief Returns the current value from the bound wxPGProperty.
		 */
		wxVariant GetItemValue() const;

		/**
		 * @brief Enables or disables the bound wxPGProperty.
		 * @param dis true to disable, false to enable.
		 * @param unspecified If true, resets the property value to unspecified.
		 */
		void DisableItem(bool dis = true, bool unspecified = false);

		/**
		 * @brief Sets the read-only state and visual styling on the bound wxPGProperty.
		 */
		void SetReadOnly(bool ro = true);

		/**
		 * @brief Returns true if the current property value differs from the initial/loaded value.
		 */
		bool HasValueChanged() const;

		/// @brief Property identifier within its page.
		wxString Name;
		/// @brief Help / description text.
		wxString Help;
		/// @brief Resolved property item type.
		ItemType Type = ItemType::Void;
		/// @brief Normalized uppercase type name (e.g. "INT", "CRONTIME").
		wxString TypeName;
		/// @brief Formatted display prompt.
		wxString Prompt;
		/// @brief Default value defined by the JSON schema.
		wxVariant DefaultValue;
		/// @brief Unit of measurement displayed in the property grid.
		wxString Um;
		/// @brief Minimum numeric bound.
		wxVariant Min;
		/// @brief Maximum numeric bound or maximum string length.
		wxVariant Max;
		/// @brief Decimal precision for floating-point properties.
		wxVariant Precision;
		/// @brief Available options for Choice, ChoiceIndex, Enum, Flags, and MultiChoice items.
		wxArrayString Items;
		/// @brief True if the property must be filled before validation succeeds.
		bool Required = false;
		/// @brief Declarative boolean/comparison expression controlling enabled state.
		wxString DisableCondition;
		/// @brief True if the property is read-only.
		bool Readonly = false;
		/// @brief Optional file dialog wildcard for File / FileFullPath items.
		wxString FileWildcard;
		/// @brief Optional display caption for Hyperlink items.
		wxString Caption;
		/// @brief Bound wxPropertyGrid property pointer (non-owning).
		wxPGProperty* Property = nullptr;
		/// @brief Owning item manager pointer (non-owning).
		IItemManager* ParentItemManager = nullptr;

	private:
		wxVariant m_initialValue;
	};

	/**
	 * @brief Represents a logical page of DataEntryItem definitions and its JSON serialization.
	 */
	class WXJDE_API DataEntryPage
	{
	public:
		/**
		 * @brief Default constructor.
		 */
		DataEntryPage() = default;

		/**
		 * @brief Constructs a DataEntryPage.
		 */
		DataEntryPage(IItemManager* itemManager, const wxString& name, const wxString& title,
			const wxString& help, const DataEntryItems& items);

		/**
		 * @brief Destructor.
		 */
		virtual ~DataEntryPage() = default;

		/**
		 * @brief Gets the current value of an item on this page.
		 */
		wxVariant GetItemValue(const wxString& itemName) const;

		/**
		 * @brief Sets the value of an item on this page and refreshes page item states.
		 */
		void SetItemValue(const wxString& itemName, const wxVariant& value);

		/**
		 * @brief Disables or enables an item on this page.
		 */
		void DisableItem(const wxString& itemName, bool dis = true);

		/**
		 * @brief Attaches a wxClientData object to an item on this page.
		 */
		void SetItemClientData(const wxString& itemName, wxClientData* cdata);

		/**
		 * @brief Attaches raw client data to an item on this page.
		 */
		void SetItemClientData(const wxString& itemName, void* cdata);

		/**
		 * @brief Serializes all value-bearing items on this page into a JSON object string
		 *        wrapped under the page's Name key.
		 */
		wxString GetJsonSettings() const;

		/**
		 * @brief Populates items on this page from a JSON settings string.
		 * @param jsonSettings JSON object containing a member matching this page's Name.
		 * @return true if the JSON was parsed and applied without structural errors.
		 */
		bool SetJsonSettings(const wxString& jsonSettings);

		/**
		 * @brief Returns true if the page contains at least one item.
		 */
		bool IsOk() const
		{
			return !Items.empty();
		}

		/**
		 * @brief Returns true if any item on this page has been modified since initialization/load.
		 */
		bool HasValueChanged() const;

		/**
		 * @brief Re-evaluates disable_if conditions for all items on this page.
		 */
		void UpdateItemsState(bool restoreDefaults = true);

		/// @brief Page identifier used as top-level key in serialized JSON.
		wxString Name;
		/// @brief Human-readable page title (shown in headers and treebook navigation).
		wxString Title;
		/// @brief Optional descriptive text displayed at the top of the page.
		wxString Help;
		/// @brief Items belonging to this page.
		DataEntryItems Items;
		/// @brief Owning item manager pointer (non-owning).
		IItemManager* ItemManager = nullptr;
	};

	/**
	 * @brief wxPanel hosting one property grid (single page) or a wxTreebook of property grids (multi-page).
	 */
	class WXJDE_API DataEntryPanel : public wxPanel
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Constructs a DataEntryPanel for the supplied pages.
		 */
		DataEntryPanel(IItemManager* itemManager, DataEntryPages* pages,
			DataEntryControllerHandle interaction, wxWindow* parent, wxWindowID id = wxID_ANY,
			const wxPoint& pos = wxDefaultPosition, const wxSize& sz = wxDefaultSize);

		/**
		 * @brief Destructor. Frees the owned DataEntryPages collection.
		 */
		~DataEntryPanel() override;

		/**
		 * @brief Returns the managed DataEntryPages vector.
		 */
		DataEntryPages* GetDataEntryPages() const
		{
			return m_pages;
		}

		/**
		 * @brief Returns the attached controller handle.
		 */
		const DataEntryControllerHandle& GetController() const
		{
			return m_interaction;
		}

		/**
		 * @brief Validates all enabled, non-read-only items across all pages.
		 *        Focuses the first invalid field and displays its error message.
		 */
		bool ValidateItem() const;

		/**
		 * @brief Re-evaluates disable_if states across all pages.
		 */
		void UpdateItemsState(bool restoreDefault);

		/**
		 * @brief Commits any pending in-place editor changes to the underlying properties.
		 */
		void CommitChanges() const;

		/**
		 * @brief Switches to the page containing prop (if multipage) and focuses the property.
		 */
		void FocusProperty(wxPGProperty* prop, size_t pageIdx);

	private:
		void OnPropertyChanging(wxPropertyGridEvent& event);
		void OnPropertyChanged(wxPropertyGridEvent& event);

		IItemManager* m_itemManager = nullptr;
		DataEntryPages* m_pages = nullptr;
		DataEntryControllerHandle m_interaction;
		wxTreebook* m_treeBook = nullptr;
	};

	/**
	 * @brief wxWizardPageSimple hosting a single DataEntryPage inside a DataEntryWizard.
	 */
	class WXJDE_API DataEntryWizardPage : public wxWizardPageSimple
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Constructs a DataEntryWizardPage.
		 */
		DataEntryWizardPage(IItemManager* itemManager, DataEntryPages* pages,
			DataEntryControllerHandle interaction, wxWindow* parent,
			wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition,
			const wxSize& sz = wxDefaultSize);

		/**
		 * @brief Destructor. Frees the owned DataEntryPages collection.
		 */
		~DataEntryWizardPage() override;

		/**
		 * @brief Returns the managed DataEntryPages vector.
		 */
		DataEntryPages* GetDataEntryPages() const
		{
			return m_pages;
		}

		/**
		 * @brief Returns the attached controller handle.
		 */
		const DataEntryControllerHandle& GetController() const
		{
			return m_interaction;
		}

		/**
		 * @brief Validates all enabled, non-read-only items on this wizard page.
		 * @param showError If true, focuses the invalid property and shows an error tooltip/dialog.
		 */
		bool ValidateItem(bool showError = true) const;

		/**
		 * @brief @brief Re-evaluates disable_if states on this page.
		 */
		void UpdateItemsState(bool restoreDefault = true);

		/**
		 * @brief Commits pending in-place editor changes on this page.
		 */
		void CommitChanges() const;

	private:
		void OnPropertyChanging(wxPropertyGridEvent& event);
		void OnPropertyChanged(wxPropertyGridEvent& event);

		IItemManager* m_itemManager = nullptr;
		DataEntryPages* m_pages = nullptr;
		DataEntryControllerHandle m_interaction;
	};

	/**
	 * @brief Creates a sequence of DataEntryWizardPage instances from a JSON schema definition.
	 */
	WXJDE_API wxVector<DataEntryWizardPage*> CreatePropertiesWizardPages(
		IItemManager* itemManager, wxWizard* parent,
		const wxString& settingsDefinition,
		DataEntryControllerHandle itemInteract = DataEntryControllerHandle());

	/**
	 * @brief Creates a DataEntryPanel from a JSON schema definition.
	 */
	WXJDE_API DataEntryPanel* CreatePropertiesPanel(
		IItemManager* itemManager, wxWindow* parent, wxWindowID id,
		const wxString& settingsDefinition,
		DataEntryControllerHandle itemInteract = DataEntryControllerHandle());

	/**
	 * @brief Modal dialog presenting one or more JSON-defined property pages with OK/Cancel validation,
	 *        dirty-checking, and window geometry persistence.
	 */
	class WXJDE_API DataEntryDialog : public wxDialog, public IItemManager
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Constructs a DataEntryDialog from a single JSON schema definition.
		 * @param jsonDefinition JSON settings schema string.
		 * @param controller Optional controller for validation and custom behavior.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial window position.
		 * @param size Initial window size.
		 * @param style wxDialog window style flags.
		 * @param userContext Optional user context pointer passed to MacroRegistry callbacks.
		 */
		DataEntryDialog(const wxString& jsonDefinition,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Constructs a DataEntryDialog merging basic and component-specific JSON schemas.
		 *        When GetJsonSettings() is called without a pageName, only specific pages are serialized.
		 * @param jsonBasicDefinition Basic JSON settings schema string.
		 * @param jsonSettingsDefinition Specific JSON settings schema string (may be empty).
		 * @param controller Optional controller for validation and custom behavior.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial window position.
		 * @param size Initial window size.
		 * @param style wxDialog window style flags.
		 * @param userContext Optional user context pointer passed to MacroRegistry callbacks.
		 */
		DataEntryDialog(const wxString& jsonBasicDefinition,
			const wxString& jsonSettingsDefinition,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Destructor.
		 */
		virtual ~DataEntryDialog() override = default;

		/**
		 * @brief Creates a DataEntryDialog from definition names registered in SettingsRegistry.
		 */
		static std::unique_ptr<DataEntryDialog> FromRegistry(
			const wxString& registryName,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Creates a DataEntryDialog from basic and specific definition names in SettingsRegistry.
		 */
		static std::unique_ptr<DataEntryDialog> FromRegistry(
			const wxString& basicRegistryName,
			const wxString& specificRegistryName,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Creates a DataEntryDialog by loading a JSON schema from a file.
		 */
		static std::unique_ptr<DataEntryDialog> FromFile(
			const wxString& jsonFilePath,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Returns IM_DIALOG.
		 */
		int GetType() const override
		{
			return IM_DIALOG;
		}

		/**
		 * @brief Returns the managed DataEntryPages, or nullptr if initialization failed.
		 */
		DataEntryPages* GetDataEntryPages() const
		{
			return m_panel ? m_panel->GetDataEntryPages() : nullptr;
		}

		/**
		 * @brief Returns true if the dialog panel was built successfully.
		 */
		bool IsOk() const
		{
			return m_panel != nullptr;
		}

		/**
		 * @brief Serializes dialog settings to a JSON string.
		 * @param pageName Optional specific page name; if empty, serializes all target pages.
		 */
		wxString GetJsonSettings(const wxString& pageName = wxEmptyString) const override;

		/**
		 * @brief Populates dialog fields from a JSON settings string.
		 * @param settings JSON object containing saved settings.
		 * @param pageName Optional specific page name; if empty, populates all target pages.
		 * @return true if applied successfully.
		 */
		bool SetJsonSettings(const wxString& settings, const wxString& pageName = wxEmptyString);

		/**
		 * @brief Returns true if any property value has been modified by the user.
		 */
		bool HasValueChanged();

	protected:
		void ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const override;

		void OnTreebookPageChanged(wxTreebookEvent& event);
		void OnTreebookPageChanging(wxTreebookEvent& event);
		void OnCancelButtonClick(wxCommandEvent& event);
		void OnCloseWindow(wxCloseEvent& event);

	private:
		void InitDialogUi(const wxString& jsonBasicDefinition,
			const wxString& jsonSettingsDefinition,
			bool singleSchemaMode,
			DataEntryControllerHandle controller,
			const wxSize& size);

		void OnOkButtonClick(wxCommandEvent& event);
		void OnResize(wxSizeEvent& event);

		int m_specificSettingsBasePageIdx = wxNOT_FOUND;
		DataEntryPanel* m_panel = nullptr;
	};
}

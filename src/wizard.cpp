/*-----------------------------------------------------------------------------
 | Title:       wizard.cpp
 | Purpose:     Generic JSON-driven wxWizard implementation.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/wizard.h"
#include "wxjde/jsonsetdef.h"
#include "internal/utils.h"

#include <algorithm>
#include <wx/msgdlg.h>
#include <wx/persist.h>
#include <wx/persist/toplevel.h>
#include <wx/settings.h>
#include <wx/sizer.h>

namespace wxJDE
{
	namespace
	{
		void UnregisterWizardPagesFromMap(DataEntryItemMap& itemMap, DataEntryWizardPage* wizPage)
		{
			if (!wizPage || !wizPage->GetDataEntryPages())
				return;

			for (const auto& page : *wizPage->GetDataEntryPages())
			{
				for (const auto& item : page.Items)
					itemMap.erase(page.Name + wxS("/") + item.Name);
			}
		}
	}

	wxBEGIN_EVENT_TABLE(DataEntryWizard, wxWizard)
		EVT_WIZARD_FINISHED(wxID_ANY, DataEntryWizard::OnWizardFinished)
		EVT_WIZARD_PAGE_CHANGED(wxID_ANY, DataEntryWizard::OnWizardPageChanged)
		EVT_WIZARD_PAGE_CHANGING(wxID_ANY, DataEntryWizard::OnWizardPageChanging)
		EVT_SIZE(DataEntryWizard::OnResize)
		EVT_INIT_DIALOG(DataEntryWizard::OnInitDialog)
	wxEND_EVENT_TABLE()

	DataEntryWizard::DataEntryWizard(DataEntryControllerHandle controller, wxWindow* parent,
		wxWindowID id, const wxString& title, const wxPoint& pos, long style, void* userContext)
		: wxWizard(parent, id, title, wxNullBitmap, pos, style)
		, IItemManager(userContext)
		, m_controller(std::move(controller))
	{
		SetSizeHints(wxDefaultSize, wxDefaultSize);
		SetBitmapPlacement(wxWIZARD_VALIGN_CENTRE);
		SetBitmapBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
	}

	DataEntryWizard::~DataEntryWizard()
	{
		m_pages.clear();
	}

	bool DataEntryWizard::Run()
	{
		if (m_pages.empty())
			return false;

		return RunWizard(m_pages[0]);
	}

	void DataEntryWizard::AddCustomPage(wxWizardPageSimple* page)
	{
		if (!page)
			return;

		m_pages.push_back(page);
		FixPageSequence();
	}

	void DataEntryWizard::OnWizardFinished(wxWizardEvent& event)
	{
		auto checkPages = [this, &event](const DataEntryWizardPageArray& pages) -> bool
		{
			for (auto* page : pages)
			{
				if (!page)
					continue;

				const bool isCurrent = (GetCurrentPage() == page);
				if (!page->ValidateItem(isCurrent))
				{
					if (!isCurrent)
					{
						ShowPage(page, false);
						page->ValidateItem(true);
					}
					event.Veto();
					return false;
				}
			}
			return true;
		};

		if (!checkPages(m_basicSettings))
			return;

		checkPages(m_specificSettings);
	}

	void DataEntryWizard::OnWizardPageChanged(wxWizardEvent& event)
	{
		for (auto* it : m_basicSettings)
		{
			if (it)
				it->UpdateItemsState(false);
		}

		for (auto* it : m_specificSettings)
		{
			if (it)
				it->UpdateItemsState(false);
		}

		event.Skip();
	}

	void DataEntryWizard::OnWizardPageChanging(wxWizardEvent& event)
	{
		if (!ValidatePage(event))
			return;
		event.Skip();
	}

	void DataEntryWizard::OnResize(wxSizeEvent& event)
	{
		event.Skip();
	}

	void DataEntryWizard::SetPersistentName(const wxString& name)
	{
		SetName(name);

		if (!m_pages.empty())
			FitToPage(m_pages[0]);

		CentreOnParent();
	}

	void DataEntryWizard::OnInitDialog(wxInitDialogEvent& event)
	{
		event.Skip();

		if (!m_persistenceRestored)
		{
			m_persistenceRestored = true;
			wxPersistenceManager::Get().RegisterAndRestore(this);
		}
	}

	void DataEntryWizard::FixPageSequence()
	{
		if (m_pages.empty())
			return;

		m_pages.front()->SetPrev(nullptr);
		for (size_t i = 1; i < m_pages.size(); ++i)
		{
			m_pages[i]->SetPrev(m_pages[i - 1]);
			m_pages[i - 1]->SetNext(m_pages[i]);
		}
		m_pages.back()->SetNext(nullptr);
	}

	int DataEntryWizard::GetPageIndex(const wxWizardPageSimple* page) const
	{
		for (size_t i = 0; i < m_pages.size(); ++i)
		{
			if (m_pages[i] == page)
				return static_cast<int>(i);
		}
		return wxNOT_FOUND;
	}

	void DataEntryWizard::UpdateWizardPageAreaMinSize(const DataEntryWizardPageArray& newPages)
	{
		if (newPages.empty() || !GetPageAreaSizer())
			return;

		wxSize maxPageSize = GetPageAreaSizer()->GetMinSize();
		for (const auto* page : newPages)
		{
			if (page)
				maxPageSize.IncTo(page->GetBestSize());
		}

		GetPageAreaSizer()->SetMinSize(maxPageSize);
		InvalidateBestSize();

		if (GetSizer())
		{
			SetMinClientSize(GetSizer()->CalcMin());

			const wxSize cur = GetSize();
			const wxSize minSz = GetMinSize();
			if (cur.x < minSz.x || cur.y < minSz.y)
				SetSize(wxMax(cur.x, minSz.x), wxMax(cur.y, minSz.y));

			Layout();
		}
	}

	bool DataEntryWizard::AddBasicSettingsPage(const wxString& settingsName)
	{
		if (settingsName.IsEmpty())
		{
			ClearBasicSettings();
			return false;
		}

		return AddBasicSettingsJson(SettingsRegistry::Get().GetJson(settingsName));
	}

	bool DataEntryWizard::AddBasicSettingsJson(const wxString& json)
	{
		ClearBasicSettings();

		if (json.IsEmpty())
			return false;

		const wxString expandedJson = detail::ExpandHexValuesInString(json);
		if (!detail::ValidateJsonString(expandedJson))
			return false;

		m_basicSettings = CreatePropertiesWizardPages(this, this, expandedJson, m_controller);
		for (auto* it : m_basicSettings)
			m_pages.push_back(it);

		FixPageSequence();

		if (m_controller)
			m_controller->InitializeEntryFields(this);

		UpdateWizardPageAreaMinSize(m_basicSettings);
		return !m_basicSettings.empty();
	}

	bool DataEntryWizard::AddBasicSettingsFile(const wxString& filePath)
	{
		wxString err;
		const wxString json = SettingsRegistry::LoadJsonFromFile(filePath, &err);
		if (json.IsEmpty())
		{
			if (!err.IsEmpty())
				wxMessageBox(err, detail::GetAppTitleFallback(), wxICON_WARNING, this);
			return false;
		}
		return AddBasicSettingsJson(json);
	}

	bool DataEntryWizard::AddSpecificSettingsPage(const wxString& settingsName)
	{
		if (settingsName.IsEmpty())
			return false;

		if (settingsName == m_prevSettingsName)
			return true;

		if (!AddSpecificSettingsJson(SettingsRegistry::Get().GetJson(settingsName)))
			return false;

		if (!m_specificSettings.empty())
			m_prevSettingsName = settingsName;

		return true;
	}

	bool DataEntryWizard::AddSpecificSettingsJson(const wxString& json)
	{
		ClearSpecificSettings();

		if (json.IsEmpty())
			return false;

		const wxString expandedJson = detail::ExpandHexValuesInString(json);
		if (!detail::ValidateJsonString(expandedJson))
			return false;

		m_specificSettings = CreatePropertiesWizardPages(this, this, expandedJson, m_controller);
		for (auto* it : m_specificSettings)
			m_pages.push_back(it);

		FixPageSequence();

		if (m_controller)
			m_controller->InitializeEntryFields(this);

		UpdateWizardPageAreaMinSize(m_specificSettings);
		return !m_specificSettings.empty();
	}

	bool DataEntryWizard::AddSpecificSettingsFile(const wxString& filePath)
	{
		wxString err;
		const wxString json = SettingsRegistry::LoadJsonFromFile(filePath, &err);
		if (json.IsEmpty())
		{
			if (!err.IsEmpty())
				wxMessageBox(err, detail::GetAppTitleFallback(), wxICON_WARNING, this);
			return false;
		}
		return AddSpecificSettingsJson(json);
	}

	void DataEntryWizard::ClearBasicSettings()
	{
		if (m_basicSettings.empty())
			return;

		for (auto* it : m_basicSettings)
		{
			const auto found = std::find(m_pages.begin(), m_pages.end(), it);
			if (found != m_pages.end())
				m_pages.erase(found);

			UnregisterWizardPagesFromMap(DataEntryItemMap, it);

			it->Hide();
			if (GetPageAreaSizer())
				GetPageAreaSizer()->Detach(it);
			it->Destroy();
		}

		m_basicSettings.clear();
		FixPageSequence();
	}

	void DataEntryWizard::ClearSpecificSettings()
	{
		if (m_specificSettings.empty())
			return;

		for (auto* it : m_specificSettings)
		{
			const auto found = std::find(m_pages.begin(), m_pages.end(), it);
			if (found != m_pages.end())
				m_pages.erase(found);

			UnregisterWizardPagesFromMap(DataEntryItemMap, it);

			it->Hide();
			if (GetPageAreaSizer())
				GetPageAreaSizer()->Detach(it);
			it->Destroy();
		}

		m_specificSettings.clear();
		m_prevSettingsName.Empty();
		FixPageSequence();
	}

	bool DataEntryWizard::ValidatePage(wxWizardEvent& event) const
	{
		if (!event.GetDirection())
			return true;

		const auto* page = dynamic_cast<const DataEntryWizardPage*>(event.GetPage());
		if (!page)
			return true;

		const bool isManaged =
			(std::find(m_basicSettings.begin(), m_basicSettings.end(), page) != m_basicSettings.end()) ||
			(std::find(m_specificSettings.begin(), m_specificSettings.end(), page) != m_specificSettings.end());

		if (isManaged && !page->ValidateItem())
		{
			event.Veto();
			return false;
		}

		return true;
	}

	wxString DataEntryWizard::GetJsonSettings(const wxString& pageName) const
	{
		if (pageName.IsEmpty() && m_specificSettings.empty())
			return wxEmptyString;

		if (!pageName.IsEmpty())
		{
			for (auto* wizPage : m_basicSettings)
			{
				if (!wizPage || !wizPage->GetDataEntryPages())
					continue;
				wizPage->CommitChanges();

				for (const auto& page : *wizPage->GetDataEntryPages())
				{
					if (page.Name.IsSameAs(pageName, false))
						return page.GetJsonSettings();
				}
			}
		}

		wxArrayString ar;
		for (auto* wizPage : m_specificSettings)
		{
			if (!wizPage || !wizPage->GetDataEntryPages())
				continue;
			wizPage->CommitChanges();

			for (const auto& page : *wizPage->GetDataEntryPages())
			{
				if (pageName.IsEmpty())
					ar.Add(page.GetJsonSettings());
				else if (page.Name.IsSameAs(pageName, false))
					return page.GetJsonSettings();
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

	bool DataEntryWizard::SetJsonSettings(const wxString& settings, const wxString& pageName)
	{
		bool ok = true;

		if (!pageName.IsEmpty())
		{
			for (auto* wizPage : m_basicSettings)
			{
				if (!wizPage || !wizPage->GetDataEntryPages())
					continue;
				for (auto& page : *wizPage->GetDataEntryPages())
				{
					if (page.Name.IsSameAs(pageName, false))
						return page.SetJsonSettings(settings);
				}
			}
		}

		for (auto* wizPage : m_specificSettings)
		{
			if (!wizPage || !wizPage->GetDataEntryPages())
				continue;
			for (auto& page : *wizPage->GetDataEntryPages())
			{
				if (!pageName.IsEmpty())
				{
					if (page.Name.IsSameAs(pageName, false))
						return page.SetJsonSettings(settings);
				}
				else
				{
					ok &= page.SetJsonSettings(settings);
				}
			}
		}

		return ok;
	}

	void DataEntryWizard::ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const
	{
		if (!fn)
			return;

		for (auto* wizPage : m_basicSettings)
		{
			if (!wizPage || !wizPage->GetDataEntryPages())
				continue;
			for (auto& page : *wizPage->GetDataEntryPages())
			{
				if (!fn(page))
					return;
			}
		}

		for (auto* wizPage : m_specificSettings)
		{
			if (!wizPage || !wizPage->GetDataEntryPages())
				continue;
			for (auto& page : *wizPage->GetDataEntryPages())
			{
				if (!fn(page))
					return;
			}
		}
	}
}

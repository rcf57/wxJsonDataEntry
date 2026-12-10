/*-----------------------------------------------------------------------------
 | Title:       main.cpp
 | Purpose:     Demo application for wxJsonDataEntry.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include <wx/wx.h>
#include <wx/propgrid/advprops.h>
#include <wx/aboutdlg.h>

#include "wxjde/version.h"
#include "wxjde/jsonsetdef.h"
#include "wxjde/macroregistry.h"
#include "wxjde/propfactory.h"
#include "wxjde/controller.h"
#include "wxjde/dataentry.h"
#include "wxjde/wizard.h"
#include <wxjde/hyperlink_prop.h>

// ---------------------------------------------------------------------------
// 1. Declarative JSON schema registered at startup (supports _() translations)
// ---------------------------------------------------------------------------
REG_JSON_SETTINGS(project_demo,
	"{"
	"  \"settings\": ["
	"    {"
	"      \"name\": \"basic_info\","
	"      \"title\": @1,"
	"      \"help\": @2,"
	"      \"properties\": ["
	"        {"
	"          \"name\": \"project\","
	"          \"help\": @3,"
	"          \"type\": \"CATEGORY\","
	"          \"prompt\": @4"
	"        },"
	"        {"
	"          \"name\": \"name\","
	"          \"help\": @5,"
	"          \"type\": \"LABEL\","
	"          \"prompt\": @6,"
	"          \"required\": true"
	"        },"
	"        {"
	"          \"name\": \"description\","
	"          \"help\": @7,"
	"          \"type\": \"STRING\","
	"          \"prompt\": @8,"
	"          \"max\": 120"
	"        },"
	"        {"
	"          \"name\": \"accent_color\","
	"          \"help\": @9,"
	"          \"type\": \"COLOR\","
	"          \"prompt\": @10,"
	"          \"default\": \"#336699\""
	"        },"
	"        {"
	"          \"name\": \"startup_event\","
	"          \"help\": @11,"
	"          \"type\": \"CHOICE\","
	"          \"items\": \"${EVENT}\","
	"          \"prompt\": @12"
	"        }"
	"      ]"
	"    },"
	"    {"
	"      \"name\": \"smtp_server\","
	"      \"title\": @13,"
	"      \"help\": @14,"
	"      \"properties\": ["
	"        {"
	"          \"name\": \"enable_smtp_server\","
	"          \"help\": @15,"
	"          \"type\": \"BOOL\","
	"          \"prompt\": @16,"
	"          \"default\": false"
	"        },"
	"        {"
	"          \"name\": \"server\","
	"          \"help\": @17,"
	"          \"type\": \"NETADDR\","
	"          \"prompt\": @18,"
	"          \"disable_if\": \"smtp_server/enable_smtp_server=false\""
	"        },"
	"        {"
	"          \"name\": \"port\","
	"          \"help\": @19,"
	"          \"type\": \"UINT\","
	"          \"prompt\": @20,"
	"          \"default\": 587,"
	"          \"min\": 1,"
	"          \"max\": 65535,"
	"          \"disable_if\": \"smtp_server/server=null || smtp_server/enable_smtp_server=false\","
	"          \"required\": true"
	"        },"
	"        {"
	"          \"name\": \"auth\","
	"          \"help\": @21,"
	"          \"type\": \"CHOICE_INDEX\","
	"          \"prompt\": @22,"
	"          \"default\": \"None\","
	"          \"items\": \"None|Login|Plain\","
	"          \"disable_if\": \"smtp_server/server=null || smtp_server/enable_smtp_server=false\""
	"        },"
	"        {"
	"          \"name\": \"sender_address\","
	"          \"help\": @23,"
	"          \"type\": \"MAIL\","
	"          \"prompt\": @24,"
	"          \"disable_if\": \"smtp_server/server=null || smtp_server/enable_smtp_server=false\","
	"          \"required\": true"
	"        },"
	"        {"
	"          \"name\": \"account\","
	"          \"help\": @25,"
	"          \"type\": \"STRING\","
	"          \"prompt\": @26,"
	"          \"disable_if\": \"smtp_server/auth=0 || smtp_server/enable_smtp_server=false\","
	"          \"required\": true"
	"        },"
    "        {"
    "          \"name\": \"password\","
    "          \"help\": @27,"
    "          \"type\": \"PASSWORD\","
    "          \"prompt\": @28,"
    "          \"disable_if\": \"smtp_server/auth=0 || smtp_server/enable_smtp_server=false\","
    "          \"required\": true"
    "        },"
    "        {"
    "          \"name\": \"test_smtp\","
    "          \"help\": @29,"
    "          \"type\": \"HYPERLINK\","
    "          \"prompt\": @30,"
    "          \"caption\": @31,"
    "          \"disable_if\": \"smtp_server/server=null || smtp_server/enable_smtp_server=false\""
    "        }"
   	"      ]"
	"    }"
	"  ]"
	"}"
	,
	/* 1*/ _("Basic information"),
	/* 2*/ _("General information used to identify and describe the project."),
	/* 3*/ _("Project identification."),
	/* 4*/ _("Project"),
	/* 5*/ _("Enter a unique name for the project."),
	/* 6*/ _("Project name"),
	/* 7*/ _("Enter a brief description (max 120 chars)."),
	/* 8*/ _("Description"),
	/* 9*/ _("Pick a theme accent color (custom registered property type)."),
	/*10*/ _("Accent color"),
	/*11*/ _("Select an event populated dynamically via MacroRegistry."),
	/*12*/ _("Startup event"),
	/*13*/ _("SMTP mail server"),
	/*14*/ _("Configure the SMTP server used for email notifications."),
	/*15*/ _("Enable or disable SMTP notifications."),
	/*16*/ _("Enable"),
	/*17*/ _("SMTP server hostname or IP address."),
	/*18*/ _("SMTP server"),
	/*19*/ _("TCP port (e.g. 25, 465, 587)."),
	/*20*/ _("Port"),
	/*21*/ _("Authentication mechanism."),
	/*22*/ _("Authentication"),
	/*23*/ _("Email address used as sender."),
	/*24*/ _("Sender address"),
	/*25*/ _("Username for SMTP authentication."),
	/*26*/ _("Account"),
	/*27*/ _("Password for SMTP authentication."),
	/*28*/ _("Password"),
	/*29*/ _("Double-click or press Enter to test the SMTP configuration."),
	/*30*/ _("SMTP test"),
	/*31*/ _("Verify email settings")
);

// ---------------------------------------------------------------------------
// 2. Optional custom controller with extra cross-field validation
// ---------------------------------------------------------------------------
class DemoController : public wxJDE::DataEntryController
{
public:
	void InitializeEntryFields(wxJDE::IItemManager* mgr) const override
	{
		if (!mgr)
			return;

		if (mgr->GetItemValue(wxS("basic_info/name")).GetString().IsEmpty())
			mgr->SetItemValue(wxS("basic_info/name"), wxS("DemoProject"));

		if (auto* link = dynamic_cast<wxJDE::HyperlinkProperty*>(
				mgr->GetItemProperty(wxS("smtp_server/test_smtp"))))
		{
			link->SetActivateCallback([mgr](const wxJDE::HyperlinkProperty&)
			{
				const wxString server = mgr->GetItemValue(wxS("smtp_server/server")).GetString();
				const wxString port = mgr->GetItemValue(wxS("smtp_server/port")).GetString();
				const wxString sender = mgr->GetItemValue(wxS("smtp_server/sender_address")).GetString();

				wxMessageBox(
					wxString::Format(
						_("Simulated SMTP verification:\n\nServer: %s\nPort: %s\nSender: %s"),
						server, port, sender),
					_("Verify email settings"),
					wxOK | wxICON_INFORMATION);
			});
		}
	}

	bool ValidateItem(const wxJDE::DataEntryItem& item, const wxVariant& optValue) const override
	{
		if (!DataEntryController::ValidateItem(item, optValue))
			return false;

		if (item.Name == wxS("name") && optValue.GetString().Lower() == wxS("reserved"))
		{
			SetValidationError(_("'reserved' cannot be used as project name."));
			return false;
		}
		return true;
	}
};

// ---------------------------------------------------------------------------
// 3. Register a custom "COLOR" property type and dynamic macro "EVENT"
// ---------------------------------------------------------------------------
static void RegisterDemoExtensions()
{
	// Dynamic macro expansion for ${EVENT}
	wxJDE::MacroRegistry::Get().RegisterChoices(wxS("EVENT"),
		[] (const wxString&, void*) -> wxArrayString
		{
			wxArrayString events;
			events.Add(wxS("OnStartup"));
			events.Add(wxS("OnConnectionLost"));
			events.Add(wxS("OnDailyBackup"));
			return events;
		});

	// Custom "COLOR" property type backed by wxColourProperty
	wxJDE::CustomPropertyHandler colorHandler;
	colorHandler.hasValue = true;
	colorHandler.onCreate = [] (wxPropertyGridPage*, wxPGProperty*,
		wxJDE::DataEntryItem& item, const wxString& fullName) -> wxPGProperty*
		{
			wxColour initCol(item.DefaultValue.GetString());
			if (!initCol.IsOk())
				initCol = *wxBLACK;
			return new wxColourProperty(item.Prompt, fullName, initCol);
		};
	colorHandler.onSetValue = [] (wxJDE::DataEntryItem& item, const wxVariant& value) -> bool
		{
			wxColour col(value.GetString());
			if (!col.IsOk())
				return false;

			wxColourPropertyValue cpv(wxPG_COLOUR_CUSTOM, col);
			wxVariant v;
			v << cpv;
			item.Property->SetValue(v);
			return true;
		};
	colorHandler.onGetValue = [] (const wxJDE::DataEntryItem& item) -> wxVariant
		{
			const wxVariant propVal = item.Property->GetValue();
			wxColour col;
			if (propVal.IsType(wxS("wxColourPropertyValue")))
			{
				wxColourPropertyValue cpv;
				cpv << propVal;
				col = cpv.m_colour;
			}
			else if (propVal.IsType(wxS("wxColour")))
			{
				col << propVal;
			}
			return wxVariant(col.IsOk() ? col.GetAsString(wxC2S_HTML_SYNTAX) : wxString());
		};
	colorHandler.onToJson = [] (const wxJDE::DataEntryItem&, const wxVariant& value) -> Json::Value
		{
			const wxString str = value.GetString();
			const wxScopedCharBuffer utf8 = str.utf8_str();
			return Json::Value(std::string(utf8.data(), utf8.length()));
		};
	colorHandler.onFromJson = [] (const wxJDE::DataEntryItem&, const Json::Value& jsonVal,
		wxVariant& outVal, wxString* errMsg) -> bool
		{
			if (!jsonVal.isString())
			{
				if (errMsg)
					*errMsg = wxS("expected color string (e.g. #RRGGBB)");
				return false;
			}
			const wxString colStr = wxString::FromUTF8(jsonVal.asString());
			if (!wxColour(colStr).IsOk())
			{
				if (errMsg)
					*errMsg = wxString::Format(wxS("invalid color '%s'"), colStr);
				return false;
			}
			outVal = colStr;
			return true;
		};

	wxJDE::PropertyTypeRegistry::Get().Register(wxS("COLOR"), std::move(colorHandler));
}

// ---------------------------------------------------------------------------
// 4. Demo Main Frame
// ---------------------------------------------------------------------------
class DemoFrame : public wxFrame
{
public:
	DemoFrame()
		: wxFrame(nullptr, wxID_ANY, wxS("wxJsonDataEntry Demo"), wxDefaultPosition, wxSize(720, 520))
	{
		auto* panel = new wxPanel(this);
		auto* rootSizer = new wxBoxSizer(wxVERTICAL);
		auto* btnSizer = new wxBoxSizer(wxHORIZONTAL);

		auto* btnDialog = new wxButton(panel, wxID_ANY, wxS("Open Settings Dialog"));
		auto* btnWizard = new wxButton(panel, wxID_ANY, wxS("Open Settings Wizard"));
		auto* btnAbout = new wxButton(panel, wxID_ABOUT, wxS("About..."));
		btnSizer->Add(btnDialog, 0, wxRIGHT, 8);
		btnSizer->Add(btnWizard, 0, wxRIGHT, 8);
		btnSizer->Add(btnAbout, 0);

		m_jsonOutput = new wxTextCtrl(panel, wxID_ANY, m_savedJson,
			wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		m_jsonOutput->SetFont(wxFontInfo(10).Family(wxFONTFAMILY_TELETYPE));

		rootSizer->Add(btnSizer, 0, wxALL, 10);
		rootSizer->Add(new wxStaticText(panel, wxID_ANY, wxS("Saved JSON Settings:")),
			0, wxLEFT | wxRIGHT, 10);
		rootSizer->Add(m_jsonOutput, 1, wxEXPAND | wxALL, 10);
		panel->SetSizer(rootSizer);

		btnDialog->Bind(wxEVT_BUTTON, &DemoFrame::OnOpenDialog, this);
		btnWizard->Bind(wxEVT_BUTTON, &DemoFrame::OnOpenWizard, this);
		btnAbout->Bind(wxEVT_BUTTON, &DemoFrame::OnAbout, this);

		Centre();
	}

private:
	void OnOpenDialog(wxCommandEvent&)
	{
		auto ctrl = std::make_shared<DemoController>();
		auto dlg = wxJDE::DataEntryDialog::FromRegistry(
			wxS("project_demo"), ctrl, this, wxS("Project Settings"),
			wxDefaultPosition, wxSize(650, 460));

		if (!m_savedJson.IsEmpty())
			dlg->SetJsonSettings(m_savedJson);

		if (dlg->ShowModal() == wxID_OK)
		{
			m_savedJson = dlg->GetJsonSettings();
			m_jsonOutput->SetValue(m_savedJson);
		}
	}

	void OnOpenWizard(wxCommandEvent&)
	{
		auto ctrl = std::make_shared<DemoController>();
		wxJDE::DataEntryWizard wiz(ctrl, this, wxID_ANY, wxS("Project Setup Wizard"));
		wiz.SetPageSize(wxSize(540, 360));

		// Optional custom intro page before JSON-generated pages
		auto* intro = new wxWizardPageSimple(&wiz);
		auto* introSizer = new wxBoxSizer(wxVERTICAL);
		introSizer->Add(
			new wxStaticText(intro, wxID_ANY,
				wxS("Welcome to the wxJsonDataEntry Wizard demo.\n\n"
				    "Click Next to configure settings generated from JSON.")),
			0, wxALL, 12);
		intro->SetSizer(introSizer);
		wiz.AddCustomPage(intro);

		wiz.AddSpecificSettingsPage(wxS("project_demo"));
		wiz.SetPersistentName(wxS("DemoProjectWizard"));

		if (!m_savedJson.IsEmpty())
			wiz.SetJsonSettings(m_savedJson);

		if (wiz.Run())
		{
			m_savedJson = wiz.GetJsonSettings();
			m_jsonOutput->SetValue(m_savedJson);
		}
	}
	
	void OnAbout(wxCommandEvent&)
	{
		const wxString arch = wxJDE::GetBuildArchString();
		const wxString wxVer = wxGetLibraryVersionInfo().GetVersionString();

		wxAboutDialogInfo info;
		info.SetName(wxS("wxJsonDataEntry Demo"));
		info.SetVersion(wxJDE::GetVersionString());
		info.SetDescription(wxString::Format(
			wxS("Declarative JSON-driven data entry demo.\n\n"
				"wxJsonDataEntry: %s (%s)\n"
				"Framework: %s\n"
				"OS: %s"),
			wxJDE::GetVersionString(),
			arch,
			wxVer,
			wxGetOsDescription()));
		info.SetCopyright(wxS("(c) Claudio Fabiano Rossato"));
		info.SetLicence(wxS("MIT License"));

		wxAboutBox(info, this);
	}

	wxTextCtrl* m_jsonOutput = nullptr;
	wxString m_savedJson =
		wxS("{\n"
		    "  \"basic_info\": {\n"
		    "    \"name\": \"MyPlant\",\n"
		    "    \"description\": \"Sample configuration\",\n"
		    "    \"accent_color\": \"#2E86AB\",\n"
		    "    \"startup_event\": \"OnStartup\"\n"
		    "  },\n"
		    "  \"smtp_server\": {\n"
		    "    \"enable_smtp_server\": true,\n"
		    "    \"server\": \"smtp.example.com\",\n"
		    "    \"port\": 587,\n"
		    "    \"auth\": 1,\n"
		    "    \"sender_address\": \"alerts@example.com\",\n"
		    "    \"account\": \"notifier\"\n"
		    "  }\n"
		    "}");
};

class DemoApp : public wxApp
{
public:
	bool OnInit() override
	{
		SetAppDisplayName(wxS("wxJsonDataEntry Demo"));
		RegisterDemoExtensions();

		auto* frame = new DemoFrame();
		frame->Show(true);
		return true;
	}
};

wxIMPLEMENT_APP(DemoApp);

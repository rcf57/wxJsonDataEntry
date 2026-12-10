/*-----------------------------------------------------------------------------
 | Title:       hyperlink_prop.cpp
 | Purpose:     Hyperlink property implementation for wxPropertyGrid.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "wxjde/hyperlink_prop.h"
#include "internal/utils.h"

#include <wx/dc.h>
#include <wx/dcbuffer.h>
#include <wx/filename.h>
#include <wx/msgdlg.h>
#include <wx/propgrid/editors.h>
#include <wx/propgrid/propgrid.h>
#include <wx/settings.h>
#include <wx/utils.h>

namespace wxJDE
{
	namespace
	{
		bool IsSystemDarkMode()
		{
#if wxCHECK_VERSION(3, 3, 0)
			return wxSystemSettings::GetAppearance().IsDark();
#else
			const wxColour bg = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
			const double lum = 0.299 * bg.Red() + 0.587 * bg.Green() + 0.114 * bg.Blue();
			return lum < 128.0;
#endif
		}

		class HyperlinkControl : public wxWindow
		{
		public:
			HyperlinkControl(wxWindow* parent, wxPGProperty* property,
				const wxPoint& pos, const wxSize& sz)
				: wxWindow(parent, wxID_ANY, pos, sz, wxBORDER_NONE | wxWANTS_CHARS)
				, m_property(property)
			{
				SetCursor(wxCURSOR_HAND);
				SetBackgroundStyle(wxBG_STYLE_PAINT);

				Bind(wxEVT_PAINT, &HyperlinkControl::OnPaint, this);
				Bind(wxEVT_LEFT_DCLICK, [this] (wxMouseEvent& e)
					{
						if (auto* hp = dynamic_cast<HyperlinkProperty*>(m_property))
							hp->Activate();
						e.Skip();
					});
				Bind(wxEVT_KEY_DOWN, [this] (wxKeyEvent& e)
					{
						if (e.GetKeyCode() == WXK_RETURN || e.GetKeyCode() == WXK_SPACE)
						{
							if (auto* hp = dynamic_cast<HyperlinkProperty*>(m_property))
								hp->Activate();
							return;
						}
						e.Skip();
					});
			}

		private:
			void OnPaint(wxPaintEvent&)
			{
				wxPaintDC dc(this);
				auto* pg = wxDynamicCast(GetParent(), wxPropertyGrid);
				const wxRect rect(GetClientSize());

				const wxColour bgCol = pg ? pg->GetCellBackgroundColour() : GetBackgroundColour();
				dc.SetBrush(wxBrush(bgCol));
				dc.SetPen(wxPen(bgCol));
				dc.DrawRectangle(rect);

				if (!m_property)
					return;

				const wxPGCell& cell = m_property->GetCell(1);
				wxColour fgCol = cell.GetFgCol().IsOk()
					? cell.GetFgCol()
					: wxColour(0, 102, 204);
				if (!m_property->IsEnabled())
					fgCol = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);

				wxFont font = cell.GetFont().IsOk() ? cell.GetFont() : GetFont();
				font.SetUnderlined(true);
				dc.SetFont(font);
				dc.SetTextForeground(fgCol);

				wxString text;
				if (const auto* hp = dynamic_cast<const HyperlinkProperty*>(m_property))
					text = hp->GetDisplayText();
				else
					text = m_property->GetDisplayedString();

				wxCoord w = 0, h = 0;
				dc.GetTextExtent(text, &w, &h);
				const int x = wxMax(2, (rect.width - w) / 2);
				const int y = (rect.height - h) / 2;
				dc.DrawText(text, x, y);
			}

			wxPGProperty* m_property = nullptr;
		};

		class HyperlinkEditor : public wxPGEditor
		{
		public:
			wxString GetName() const override
			{
				return wxS("HyperlinkEditor");
			}

			wxPGWindowList CreateControls(wxPropertyGrid* propgrid,
				wxPGProperty* property,
				const wxPoint& pos,
				const wxSize& sz) const override
			{
				return wxPGWindowList(new HyperlinkControl(propgrid, property, pos, sz));
			}

			void UpdateControl(wxPGProperty* WXUNUSED(property), wxWindow* ctrl) const override
			{
				if (ctrl)
					ctrl->Refresh();
			}

			bool OnEvent(wxPropertyGrid* WXUNUSED(propgrid),
				wxPGProperty* WXUNUSED(property),
				wxWindow* WXUNUSED(wnd_primary),
				wxEvent& WXUNUSED(event)) const override
			{
				// La proprietà è di sola lettura: il valore non viene mai modificato dall'editor.
				return false;
			}

			void DrawValue(wxDC& dc, const wxRect& rect,
				wxPGProperty* property, const wxString& text) const override
			{
				if (auto* r = property->GetCellRenderer(1))
					r->Render(dc, rect, property->GetGrid(), property, 1, 0, 0);
				else
					wxPGEditor::DrawValue(dc, rect, property, text);
			}
		}; 
#if 0
		class HyperlinkEditor : public wxPGTextCtrlEditor
		{
		public:
			wxPGWindowList CreateControls(wxPropertyGrid* propgrid,
				wxPGProperty* property,
				const wxPoint& pos,
				const wxSize& sz) const override
			{
				auto winList = wxPGTextCtrlEditor::CreateControls(propgrid, property, pos, sz);
				auto* textCtrl = wxDynamicCast(winList.GetPrimary(), wxTextCtrl);

				if (textCtrl)
				{
					textCtrl->SetWindowStyle(wxTE_READONLY | wxTE_CENTRE | wxBORDER_NONE);
					textCtrl->SetCursor(wxCURSOR_HAND);

					const wxPGCell& cell = property->GetCell(1);
					const wxColour linkColor = cell.GetFgCol().IsOk()
						? cell.GetFgCol()
						: wxColour(0, 102, 204);
					textCtrl->SetForegroundColour(linkColor);
					textCtrl->SetBackgroundColour(propgrid->GetCellBackgroundColour());

					wxFont font = textCtrl->GetFont();
					font.SetUnderlined(true);
					textCtrl->SetFont(font);

					if (const auto* hp = dynamic_cast<const HyperlinkProperty*>(property))
						textCtrl->ChangeValue(hp->GetDisplayText());

					textCtrl->Bind(wxEVT_LEFT_DCLICK, [property](wxMouseEvent& e)
					{
						if (auto* hp = dynamic_cast<HyperlinkProperty*>(property))
							hp->Activate();
						e.Skip();
					});

					textCtrl->Bind(wxEVT_KEY_DOWN, [property](wxKeyEvent& e)
					{
						if (e.GetKeyCode() == WXK_RETURN || e.GetKeyCode() == WXK_SPACE)
						{
							if (auto* hp = dynamic_cast<HyperlinkProperty*>(property))
								hp->Activate();
							return;
						}
						e.Skip();
					});
				}

				return winList;
			}

			void OnFocus(wxPGProperty* property, wxWindow* wnd) const override
			{
				if (auto* textCtrl = wxDynamicCast(wnd, wxTextCtrl))
				{
					if (const auto* hp = dynamic_cast<const HyperlinkProperty*>(property))
						textCtrl->ChangeValue(hp->GetDisplayText());
				}
			}
		};
#endif
		class HyperlinkCellRenderer : public wxPGDefaultRenderer
		{
		public:
			bool Render(wxDC& dc, const wxRect& rect,
				const wxPropertyGrid* propertyGrid,
				wxPGProperty* property,
				int column, int item, int flags) const override
			{
				wxUnusedVar(item);
				wxUnusedVar(flags);

				const wxFont oldFont = dc.GetFont();
				const wxColour oldFg = dc.GetTextForeground();

				const wxPGCell& cell = property->GetCell(column);
				const wxColour bgCol = propertyGrid->GetCellBackgroundColour();
				wxColour fgCol = cell.GetFgCol().IsOk()
					? cell.GetFgCol()
					: propertyGrid->GetCellTextColour();
					
				if (!property->IsEnabled())
					fgCol = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);

				dc.SetBrush(wxBrush(bgCol));
				dc.SetPen(wxPen(bgCol));
				dc.DrawRectangle(rect);

				if (cell.GetFont().IsOk())
					dc.SetFont(cell.GetFont());
				else
					dc.SetFont(propertyGrid->GetFont());

				dc.SetTextForeground(fgCol);
				dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);

				wxString text;
				if (const auto* hp = dynamic_cast<const HyperlinkProperty*>(property))
					text = hp->GetDisplayText();
				else
					text = property->GetDisplayedString();
				
				wxCoord textW = 0;
				wxCoord textH = 0;
				dc.GetTextExtent(text, &textW, &textH);

				int x = rect.x + (rect.width - textW) / 2;
				const int y = rect.y + (rect.height - textH) / 2;
				if (x < rect.x + 2)
					x = rect.x + 2;

				dc.DrawText(text, x, y);

				dc.SetFont(oldFont);
				dc.SetTextForeground(oldFg);
				return true;
			}
		};
	}

	wxIMPLEMENT_DYNAMIC_CLASS(HyperlinkProperty, wxStringProperty);

	HyperlinkProperty::HyperlinkProperty()
		: wxStringProperty()
	{
		UpdateVisualAppearance();
#if wxCHECK_VERSION(3, 3, 0)
		SetFlag(wxPGFlags::ReadOnly);
#else
		SetFlag(wxPG_PROP_READONLY);
#endif
	}

	HyperlinkProperty::HyperlinkProperty(
		const wxString& label,
		const wxString& name,
		const wxString& target,
		const wxString& caption)
		: wxStringProperty(label, name, target)
		, m_target(target)
		, m_caption(caption)
	{
		m_value = m_target;
		UpdateVisualAppearance();
#if wxCHECK_VERSION(3, 3, 0)
		SetFlag(wxPGFlags::ReadOnly);
#else
		SetFlag(wxPG_PROP_READONLY);
#endif
	}

	const wxString& HyperlinkProperty::GetTarget() const
	{
		return m_target;
	}

	void HyperlinkProperty::SetTarget(const wxString& target)
	{
		SetValue(target);
	}

	const wxString& HyperlinkProperty::GetCaption() const
	{
		return m_caption;
	}

	void HyperlinkProperty::SetCaption(const wxString& caption)
	{
		m_caption = caption;
		RecreateEditor();
		if (GetGrid())
			GetGrid()->RefreshProperty(this);
	}

	void HyperlinkProperty::SetActivateCallback(ActivateCallback callback)
	{
		m_activateCallback = std::move(callback);
	}

	bool HyperlinkProperty::HasActivateCallback() const
	{
		return static_cast<bool>(m_activateCallback);
	}

	void HyperlinkProperty::Activate() const
	{
		if (m_activateCallback)
		{
			m_activateCallback(*this);
			return;
		}

		const wxString resolvedTarget = ResolveHyperlinkTarget(m_target);
		if (resolvedTarget.IsEmpty())
			return;

		if (IsUrl(resolvedTarget))
		{
			wxLaunchDefaultBrowser(resolvedTarget);
		}
		else if (!wxLaunchDefaultApplication(resolvedTarget))
		{
			wxMessageBox(
				wxString::Format(_("Unable to open resource or no associated application found:\n%s"), resolvedTarget),
				detail::GetAppTitleFallback(),
				wxOK | wxICON_WARNING);
		}
	}

#if wxCHECK_VERSION(3, 3, 0)
	wxString HyperlinkProperty::ValueToString(wxVariant& value, wxPGPropValFormatFlags flags) const
	{
		if ((flags & wxPGPropValFormatFlags::FullValue) == wxPGPropValFormatFlags::Null && !m_caption.IsEmpty())
			return m_caption;
		return value.GetString();
	}

	bool HyperlinkProperty::StringToValue(wxVariant& variant, const wxString& text,
		wxPGPropValFormatFlags WXUNUSED(flags)) const
	{
		variant = text;
		return true;
	}
#else
	wxString HyperlinkProperty::ValueToString(wxVariant& value, int argFlags) const
	{
		if ((argFlags & wxPG_FULL_VALUE) == 0 && !m_caption.IsEmpty())
			return m_caption;
		return value.GetString();
	}

	bool HyperlinkProperty::StringToValue(wxVariant& variant, const wxString& text,
		int WXUNUSED(argFlags)) const
	{
		variant = text;
		return true;
	}
#endif

	void HyperlinkProperty::OnSetValue()
	{
		m_target = m_value.GetString();
		UpdateVisualAppearance();
	}

	wxPGCellRenderer* HyperlinkProperty::GetCellRenderer(int column) const
	{
		if (column == 1)
		{
			static HyperlinkCellRenderer s_renderer;
			return &s_renderer;
		}
		return wxStringProperty::GetCellRenderer(column);
	}

	void HyperlinkProperty::UpdateVisualAppearance()
	{
		wxPGCell& cell = GetCell(1);

		wxColour linkColour;
		if (IsSystemDarkMode())
		{
			linkColour = wxColour(88, 166, 255);
		}
		else
		{
			linkColour = wxSystemSettings::GetColour(wxSYS_COLOUR_HOTLIGHT);
			if (!linkColour.IsOk())
				linkColour = wxColour(0, 102, 204);
		}

		cell.SetFgCol(linkColour);

		wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
		font.SetUnderlined(true);
		cell.SetFont(font);
	}

	const wxPGEditor* HyperlinkProperty::DoGetEditorClass() const
	{
		static HyperlinkEditor s_editor;
		return &s_editor;
	}

	bool HyperlinkProperty::IsUrl(const wxString& target) const
	{
		const wxString lower = target.Lower();
		return lower.StartsWith(wxS("http://")) ||
			lower.StartsWith(wxS("https://")) ||
			lower.StartsWith(wxS("mailto:")) ||
			lower.StartsWith(wxS("www."));
	}

	wxString HyperlinkProperty::ResolveHyperlinkTarget(const wxString& target) const
	{
		if (IsUrl(target))
		{
			if (target.Lower().StartsWith(wxS("www.")))
				return wxS("https://") + target;
			return target;
		}

		wxFileName file(target);
		constexpr int normFlags = wxPATH_NORM_ENV_VARS | wxPATH_NORM_DOTS | wxPATH_NORM_TILDE;
		if (file.Normalize(normFlags))
			return file.GetFullPath();

		return target;
	}
}

/**
 * @file hyperlink_prop.h
 * @brief Interactive hyperlink property for wxPropertyGrid.
 * @details Implements a read-only string property that can launch a URL or local
 *          target, or delegate activation to an application-provided callback.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
 */
#pragma once

#include <functional>
#include <wx/propgrid/props.h>
#include "wxjde/export.h"

namespace wxJDE
{
	/**
	 * @brief A read-only wxPropertyGrid property that renders as an interactive hyperlink.
	 *
	 * Supports web URLs, local files/folders (with environment variable and relative path
	 * expansion), an optional display caption distinct from the target, and an optional
	 * activation callback (e.g. for "Test connection" or custom actions).
	 */
	class WXJDE_API HyperlinkProperty : public wxStringProperty
	{
		wxDECLARE_DYNAMIC_CLASS(HyperlinkProperty);

	public:
		/// @brief Callback invoked when the hyperlink is activated (double-click or Enter/Space).
		using ActivateCallback = std::function<void(const HyperlinkProperty&)>;

		/**
		 * @brief Default constructor.
		 */
		HyperlinkProperty();

		/**
		 * @brief Constructs a hyperlink property.
		 * @param label Display label in the property-grid label column.
		 * @param name Internal property name.
		 * @param target Target URL or file/directory path.
		 * @param caption Optional display text shown instead of target.
		 */
		HyperlinkProperty(
			const wxString& label,
			const wxString& name,
			const wxString& target,
			const wxString& caption = wxEmptyString);

		/**
		 * @brief Destructor.
		 */
		~HyperlinkProperty() override = default;

		/**
		 * @brief Returns the hyperlink target URL or path.
		 */
		const wxString& GetTarget() const;

		/**
		 * @brief Sets the hyperlink target URL or path.
		 */
		void SetTarget(const wxString& target);

		/**
		 * @brief Returns the optional display caption (may be empty if target is displayed directly).
		 */
		const wxString& GetCaption() const;

		/**
		 * @brief Sets the optional display caption and refreshes the property cell.
		 */
		void SetCaption(const wxString& caption);

		/**
		 * @brief Returns the text displayed in the grid (caption if non-empty, otherwise target).
		 */
		const wxString& GetDisplayText() const
		{
			return m_caption.IsEmpty() ? m_target : m_caption;
		}

		/**
		 * @brief Registers a callback for hyperlink activation.
		 * @details When a callback is installed it replaces the default behavior of
		 *          opening the target with the operating system or browser.
		 * @param callback Function invoked with this property when activated. An empty
		 *        callback restores the default activation behavior.
		 */
		void SetActivateCallback(ActivateCallback callback);

		/**
		 * @brief Returns true if a custom activation callback is registered.
		 */
		bool HasActivateCallback() const;

		/**
		 * @brief Activates the hyperlink.
		 * @details Invokes the registered callback when present; otherwise attempts to
		 *          open the resolved URL or local file using the platform facilities.
		 */
		void Activate() const;

#if wxCHECK_VERSION(3, 3, 0)
		wxString ValueToString(
			wxVariant& value,
			wxPGPropValFormatFlags flags = wxPGPropValFormatFlags::Null) const override;

		bool StringToValue(wxVariant& variant, const wxString& text,
			wxPGPropValFormatFlags flags = wxPGPropValFormatFlags::Null) const override;
#else
		wxString ValueToString(wxVariant& value, int argFlags = 0) const override;

		bool StringToValue(wxVariant& variant, const wxString& text, int argFlags = 0) const override;
#endif

		/// @brief Updates the property appearance after its value has been assigned.
		void OnSetValue() override;

	private:
		/// @brief Returns the renderer used to display the hyperlink cell.
		wxPGCellRenderer* GetCellRenderer(int column) const override;
		/// @brief Returns the property-grid editor implementation (if any).
		const wxPGEditor* DoGetEditorClass() const override;

		/// @brief Refreshes visual attributes according to the current hyperlink state.
		void UpdateVisualAppearance();
		/// @brief Determines whether a target uses a supported URL scheme.
		bool IsUrl(const wxString& target) const;
		/// @brief Expands and resolves a URL or local path before activation.
		wxString ResolveHyperlinkTarget(const wxString& target) const;

		wxString m_target;
		wxString m_caption;
		ActivateCallback m_activateCallback;
	};
}

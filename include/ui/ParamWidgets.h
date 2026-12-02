// ParamWidgets.h - ImGui widgets for module parameters (shared by the node
// bodies in the Scene Editor and the Parameters panel)

#pragma once

namespace Fractal {

struct ModuleParameter;

namespace ParamWidgets {

// Draws the value widget (label handled by caller in compact mode).
// compact = node body: small drag fields, no label text in the widget.
// Returns true if the value changed.
bool drawValue(ModuleParameter& p, bool compact, float width);

// The chain-link button + its popup editor. Returns true if the link changed.
bool drawLinkButton(ModuleParameter& p);

// Full link editor (used inside the popup and the Parameters panel)
bool drawLinkEditor(ModuleParameter& p);

} // namespace ParamWidgets
} // namespace Fractal

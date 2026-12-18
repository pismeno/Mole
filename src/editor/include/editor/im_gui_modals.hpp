#pragma once

namespace mole {

/**
 * @brief Shared behavior of the editor's ImGui modals: centered, not movable by the user (also pass
 * ImGuiWindowFlags_NoMove to the modal), and closed by a click outside them like a non-modal popup.
 *
 * Usage: `center_next_modal();` right before `ImGuiPopupModalScope`, then `close_modal_on_outside_click();` as the first
 * line inside it.
 */

/** @brief Centers the next window on the main viewport each time it appears, so a NoMove modal never keeps a stale position. */
void center_next_modal();

/**
 * @brief Closes the current modal when the left mouse button is clicked outside it. Call inside the modal. A popup
 * opened from inside the modal (e.g. a combo) doesn't count as outside.
 */
void close_modal_on_outside_click();

} // mole

//***************************************************************************
// How the interface the port draws itself looks: panels, buttons, cards, bars
// and icons of the screens the original game did not have. Every element
// (gui/uiskin_elements.h) has default colours here and can be replaced by
// files in the game folder or in a mod, without touching code:
//
//   data/art/ui/<element>.tga   its picture, cut in nine (gui/nineslice.h)
//   data/art/ui/<element>.fit   its colours and the picture's margins
//
// Files are looked up once, when an element is first drawn. New screens draw
// their boxes with this, not with drawRect.
//***************************************************************************

#ifndef UISKIN_H
#define UISKIN_H

#include "utilities.h"
#include "uiskin_elements.h"

namespace uiskin {

enum Element {
	NO_FAMILY = -1,
#define UI_SKIN_ID(id, name, family, fill, border, width, text) id,
	UI_SKIN_ELEMENTS(UI_SKIN_ID)
#undef UI_SKIN_ID
	ELEMENT_COUNT,
	FIRST_ICON = ICON_KILLS		// the rest of the table: icons
};

// The element's picture over the box, or its fill and border when it has none.
// tint multiplies the picture or the fill (the colour of a side or player).
void Draw (Element element, const GUI_RECT& box, DWORD tint = 0xffffffff);

// Only the picture; false when there is none and the caller draws the element
// itself (icons).
bool DrawPicture (Element element, const GUI_RECT& box, DWORD tint = 0xffffffff);

// The colour of the element's main text.
DWORD TextColor (Element element);

// The state a button, box or item is in.
inline Element State (Element normal, Element hover, Element disabled, bool enabled, bool hovered) {
	return !enabled ? disabled : hovered ? hover : normal;
}

} // namespace uiskin

#endif

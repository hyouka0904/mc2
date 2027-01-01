//***************************************************************************
// The interface elements the port draws itself: every one can get a picture
// and other colours from files (gui/uiskin.h). One row per element:
//
//   X(id, file name, family, fill, border, border width, text)
//
// Colours are ARGB, 0 = nothing drawn. An element without a picture of its
// own uses its family's (never its colours). A chosen state has no family: it
// must not look like the others when only those have a picture. The tables in
// doc/<lang>/modding.md list every file name (ctest ui_skin_docs).
//***************************************************************************

#ifndef UISKIN_ELEMENTS_H
#define UISKIN_ELEMENTS_H

#define UI_SKIN_ELEMENTS(X) \
	/* buttons */ \
	X(BUTTON,             "button",               NO_FAMILY,    0,          0xffff941e, 1, 0xffff941e) \
	X(BUTTON_HOVER,       "button_hover",         BUTTON,       0,          0xffffb14a, 1, 0xffffb14a) \
	X(BUTTON_DISABLED,    "button_disabled",      BUTTON,       0,          0xff858585, 1, 0xff858585) \
	X(CHECKBOX,           "checkbox",             NO_FAMILY,    0,          0xffff941e, 1, 0) \
	X(CHECKBOX_DISABLED,  "checkbox_disabled",    CHECKBOX,     0,          0xff858585, 1, 0) \
	X(TICK,               "tick",                 NO_FAMILY,    0xffff941e, 0,          1, 0) \
	X(TICK_DISABLED,      "tick_disabled",        TICK,         0xff858585, 0,          1, 0) \
	/* drop-down boxes and lists */ \
	X(DROPDOWN,           "dropdown",             NO_FAMILY,    0xe0000000, 0xffff941e, 1, 0xffff941e) \
	X(DROPDOWN_HOVER,     "dropdown_hover",       DROPDOWN,     0xe0000000, 0xffffb14a, 1, 0xffff941e) \
	X(DROPDOWN_DISABLED,  "dropdown_disabled",    DROPDOWN,     0xe0000000, 0xff858585, 1, 0xffc0c0c0) \
	X(DROPDOWN_LIST,      "dropdown_list",        NO_FAMILY,    0xf0000000, 0xffff941e, 1, 0xffff941e) \
	X(DROPDOWN_ROW_HOVER, "dropdown_row_hover",   NO_FAMILY,    0xff6a3000, 0,          1, 0) \
	X(FILTER,             "filter",               DROPDOWN,     0xe0000000, 0xffff941e, 1, 0xffff941e) \
	X(FILTER_HOVER,       "filter_hover",         FILTER,       0xe0000000, 0xffffb14a, 1, 0xffffb14a) \
	X(CHAT_TARGET,        "chat_target",          NO_FAMILY,    0xff201b15, 0,          1, 0xffffffff) \
	X(CHAT_TARGET_CHOSEN, "chat_target_chosen",   NO_FAMILY,    0xff5a4923, 0,          1, 0xffffffff) \
	X(MOD_LIST,           "mod_list",             NO_FAMILY,    0,          0xffff941e, 1, 0) \
	X(MOD_LIST_CHOSEN,    "mod_list_chosen",      NO_FAMILY,    0xff4a2a08, 0,          1, 0) \
	/* panels */ \
	X(PANEL,              "panel",                NO_FAMILY,    0,          0,          1, 0) \
	X(SYSTEM_MENU,        "system_menu",          PANEL,        0xec000000, 0xffc66600, 1, 0) \
	X(QUESTION,           "question",             PANEL,        0xf0000000, 0xffff941e, 1, 0xffffffff) \
	X(TUTORIAL_CARD,      "tutorial_card",        PANEL,        0xf0000000, 0xffff941e, 1, 0xffffffff) \
	X(MISSION_CARD,       "mission_card",         PANEL,        0xe0000000, 0xffff941e, 1, 0xffffffff) \
	X(TOOLTIP,            "tooltip",              PANEL,        0xe0000000, 0xffff941e, 1, 0xffffffff) \
	X(ADDRESS_LIST,       "address_list",         PANEL,        0xf0000000, 0xffff941e, 1, 0xffffffff) \
	X(DESIGN_HINT,        "design_hint",          PANEL,        0xff000000, 0xff925300, 1, 0xffc66600) \
	X(LOADOUT,            "loadout",              PANEL,        0xff000000, 0xffc66600, 1, 0xffffffff) \
	X(STATS_PANEL,        "stats_panel",          PANEL,        0xa0080c10, 0x60a0c8e6, 1, 0xffe8e8e8) \
	X(SCORE_PANEL,        "score_panel",          PANEL,        0xa0080c10, 0,          1, 0xffe8e8e8) \
	X(TUTORIAL_FRAME,     "tutorial_frame",       NO_FAMILY,    0,          0xffffd000, 2, 0) \
	/* the roguelike run's shop in the room */ \
	X(SHOP_ITEM,          "shop_item",            NO_FAMILY,    0xc0000000, 0,          1, 0xffffffff) \
	X(SHOP_ITEM_HOVER,    "shop_item_hover",      SHOP_ITEM,    0xff6a3000, 0,          1, 0xffffffff) \
	X(SHOP_ITEM_CHOSEN,   "shop_item_chosen",     NO_FAMILY,    0xff304060, 0,          1, 0xffffffff) \
	X(SHOP_ITEM_LOCKED,   "shop_item_locked",     SHOP_ITEM,    0xc0000000, 0,          1, 0xff9a9a9a) \
	/* the results screen of the new modes */ \
	X(RESULTS_PANEL,      "results_panel",        NO_FAMILY,    0xff040608, 0,          1, 0) \
	X(RESULTS_WON,        "results_won",          NO_FAMILY,    0xff142818, 0,          1, 0xff78eb78) \
	X(RESULTS_LOST,       "results_lost",         NO_FAMILY,    0xff2a1410, 0,          1, 0xffff6a50) \
	X(RESULTS_CARD,       "results_card",         PANEL,        0xff0e1218, 0xff3c5064, 1, 0xffebf0f5) \
	X(RESULTS_AWARD,      "results_award",        NO_FAMILY,    0xff241c0c, 0xffffa020, 1, 0xffffbe46) \
	X(RESULTS_ROW,        "results_row",          NO_FAMILY,    0xff141a22, 0,          1, 0xffaab9c8) \
	X(RESULTS_ROW_ODD,    "results_row_odd",      RESULTS_ROW,  0xff0e1218, 0,          1, 0xffaab9c8) \
	/* bars: the fill is white here and takes the colour of a side or player */ \
	X(SCORE_BAR,          "score_bar",            NO_FAMILY,    0xff202020, 0,          1, 0) \
	X(SHARE_BAR,          "share_bar",            SCORE_BAR,    0xff28303a, 0,          1, 0) \
	X(BAR_FILL,           "bar_fill",             NO_FAMILY,    0xffffffff, 0,          1, 0) \
	X(SCORE_POINT,        "score_point",          NO_FAMILY,    0xffffffff, 0,          1, 0xffe8e8e8) \
	/* icons (nothing else after these): without a picture their screens draw them */ \
	X(ICON_KILLS,         "icon_kills",           NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_MECH_KILLS,    "icon_mech_kills",      NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_LOSSES,        "icon_losses",          NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_DAMAGE_DEALT,  "icon_damage_dealt",    NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_DAMAGE_TAKEN,  "icon_damage_taken",    NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_ARROW_DOWN,    "icon_arrow_down",      NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_ARROW_UP,      "icon_arrow_up",        NO_FAMILY,    0,          0,          1, 0) \
	X(ICON_SUPPLY_CRATE,  "icon_supply_crate",    NO_FAMILY,    0,          0,          1, 0)

#endif

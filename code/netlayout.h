// SPDX-License-Identifier: GPL-3.0-only
// Layout fingerprint of the LAN multiplayer wire format.
//
// Builds only play together when their wire stamps match. The stamp is
// MC2_NET_PROTOCOL_STAMP plus the layout fingerprint below, so a structure
// that changes size changes the stamp by itself; MC2_NET_PROTOCOL_STAMP is
// bumped by hand only for changes inside a field (bit layouts, meanings).
// unit_netlayout records the fingerprint once for every platform: builds for
// different systems must agree on it.
#pragma once

#include <cstdint>

// FNV-1a over the sizes of every MCMSG_* class and wire structure in use.
uint32_t NetLayoutHash();

// What builds compare: "MC2NET-14.3afd" (MC2_NET_PROTOCOL_STAMP, a dot and
// 16 bits of NetLayoutHash), at most 14 characters.
const char* NetWireStamp();

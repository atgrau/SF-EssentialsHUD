// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "icons.h"

#include <iterator>

struct AfflictionKeyword
{
	std::uint32_t id;
	int           type;  // index of kAfflictionIcons
};

// Starfield.esm: the keywords ENV_Icon_PE_AFFL_* that tell the game which icon an
// affliction has. A plain table: as a list of std::initializer_list the compiler left it
// without its data, and reading it closed the game
inline constexpr AfflictionKeyword kAfflictionKeywords[] = {
	{ 0x303981, 0 },  // puncture wounds
	{ 0x30398A, 0 },  // contusions
	{ 0x303992, 0 },  // lacerations
	{ 0x303988, 1 },  // burns
	{ 0x30398E, 1 },  // frostbite
	{ 0x303987, 2 },  // brain injury
	{ 0x303989, 2 },  // concussion
	{ 0x30398F, 2 },  // heatstroke
	{ 0x303990, 2 },  // hernia
	{ 0x303991, 2 },  // hypothermia
	{ 0x303993, 2 },  // lung damage
	{ 0x303994, 2 },  // poisoning
	{ 0x303995, 2 },  // radiation
	{ 0x30398B, 3 },  // dislocated limb
	{ 0x30398C, 3 },  // fractured limb
	{ 0x30398D, 3 },  // fractured skull
	{ 0x303996, 3 },  // sprain
	{ 0x303997, 3 },  // torn muscle
	{ 0x303982, 4 },  // infections
	{ 0x303983, 4 },
	{ 0x303984, 4 },
	{ 0x303985, 4 },
	{ 0x303986, 4 },
};

// -1 when the keyword is not one of them
inline int AfflictionTypeOf(std::uint32_t a_id)
{
	for (const auto& [id, type] : kAfflictionKeywords)
		if (id == a_id)
			return type;
	return -1;
}

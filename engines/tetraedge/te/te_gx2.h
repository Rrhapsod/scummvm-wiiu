/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef TETRAEDGE_TE_TE_GX2_H
#define TETRAEDGE_TE_TE_GX2_H

/*
 * GX2 renderer for the Tetraedge engine on the Wii U. It uses the GX2 layer of
 * the Grim renderer (engines/grim/gx2) and therefore needs ENABLE_GRIM. Without
 * it, the engine uses TinyGL.
 */
#if defined(__WIIU__) && defined(ENABLE_GRIM)
#define TETRAEDGE_GX2 1

namespace Tetraedge {
/** true if GX2 is used (default); renderer=software selects TinyGL */
bool teGx2Enabled();
}
#endif

#endif

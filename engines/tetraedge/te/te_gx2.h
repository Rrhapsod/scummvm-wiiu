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
 * GX2-Renderer der Syberia-Engine fuer die Wii U (12.12.2026). Er benutzt die
 * GX2-Schicht des Grim-Renderers (engines/grim/gx2), deshalb nur, wenn Grim
 * mitgebaut wird. Mit TinyGL kam Syberia auf der Wii U auf 0,1 bis 1 Bild/s.
 */
#if defined(__WIIU__) && defined(ENABLE_GRIM)
#define TETRAEDGE_GX2 1

namespace Tetraedge {
/** true, wenn GX2 zeichnet (Standard); renderer=software waehlt TinyGL */
bool teGx2Aktiv();
}
#endif

#endif

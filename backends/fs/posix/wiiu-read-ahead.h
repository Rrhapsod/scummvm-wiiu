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

#ifndef BACKENDS_FS_POSIX_WIIU_READ_AHEAD_H
#define BACKENDS_FS_POSIX_WIIU_READ_AHEAD_H

#include "common/stream.h"
#include "common/str.h"

/**
 * Read-ahead is off by default. An engine turns it on while it runs, for the
 * streams that are opened from then on.
 */
void wiiuSetReadAhead(bool enabled);
bool wiiuReadAheadEnabled();

/**
 * Wraps a read stream of a large file so that a thread reads ahead once the
 * file is read sequentially. Returns the stream itself for small files. Takes
 * ownership of @p direct.
 */
Common::SeekableReadStream *wiiuWrapReadAhead(Common::SeekableReadStream *direct, const Common::String &path);

#endif

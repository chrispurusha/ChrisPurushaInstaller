/*
 * ChrisPurushaInstaller - the window.
 *
 * Copyright (C) 2026 Chris Turner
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
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// Notes: Docs/code-notes/ciDraw.md

#ifndef __CI_DRAW_H__
#define __CI_DRAW_H__

#include <stdbool.h>

#define CI_CANVAS_W    (860.0)
#define CI_CANVAS_H    (760.0)

void ci_draw_init(void);
void ci_draw_turn_tooltips(void);
bool ci_draw_key(void * user, int glfwKey, unsigned int codepoint, bool isRepeat);
void ci_draw_frame(void * user, int pixelWidth, int pixelHeight);
bool ci_draw_press(void * user, double x, double y);
bool ci_draw_keeps_pointer(void * user);
void ci_draw_drag_to(void * user, double x, double y);
void ci_draw_release(void * user, double x, double y);
void ci_draw_pointer(double x, double y);
void ci_draw_scroll(void * user, double x, double y, double dy);

#endif // __CI_DRAW_H__

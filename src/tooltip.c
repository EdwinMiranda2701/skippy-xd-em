/* Skippy-xd-em
 *
 * Copyright (C) 2004 Hyriand <hyriand@thegraveyard.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "skippy.h"

void
tooltip_destroy(Tooltip *tt)
{
	session_t * const ps = tt->mainwin->ps;

	if(tt->text)
		free(tt->text);
	if(tt->font)
		XftFontClose(ps->dpy, tt->font);
	if(tt->draw)
		XftDrawDestroy(tt->draw);
	if(tt->color.pixel != None)
		XftColorFree(ps->dpy,
		             tt->mainwin->visual,
		             tt->mainwin->colormap,
		             &tt->color);
	if(tt->background.pixel != None)
		XftColorFree(ps->dpy,
		             tt->mainwin->visual,
		             tt->mainwin->colormap,
		             &tt->background);
	if(tt->backgroundHighlight.pixel != None)
		XftColorFree(ps->dpy,
		             tt->mainwin->visual,
		             tt->mainwin->colormap,
		             &tt->backgroundHighlight);
	if(tt->border.pixel != None)
		XftColorFree(ps->dpy,
		             tt->mainwin->visual,
		             tt->mainwin->colormap,
		             &tt->border);
	if(tt->outline.pixel != None)
		XftColorFree(ps->dpy,
		             tt->mainwin->visual,
		             tt->mainwin->colormap,
		             &tt->outline);
	if(tt->window != None)
		XDestroyWindow(ps->dpy, tt->window);
	
	free(tt);
}

Tooltip *
tooltip_create(MainWin *mw) {
	session_t * const ps = mw->ps;
	const char *tmp;
	long int tmp_l;
	
	Tooltip *tt = allocchk(malloc(sizeof(Tooltip)));
	
	tt->mainwin = mw;
	tt->window = None;
	tt->font = 0;
	tt->draw = 0;
	tt->text = 0;
	tt->text_len = 0;
	tt->mapped = false;
	tt->color.pixel = tt->background.pixel = tt->backgroundHighlight.pixel =
		tt->border.pixel = tt->outline.pixel = None;
	
	{
		XSetWindowAttributes attr = {
			.override_redirect = True,
			.border_pixel = None,
			.background_pixel = None,
			.event_mask = ExposureMask,
			.colormap = mw->colormap,
		};
		
		tt->window = XCreateWindow(ps->dpy,
				ps->o.pseudoTrans ? mw->window : ps->root,
				ps->o.pseudoTrans ? mw->x : 0, ps->o.pseudoTrans ? mw->y : 0,
				1, 1, 0,
				mw->depth, InputOutput, mw->visual,
				CWBorderPixel|CWBackPixel|CWOverrideRedirect|CWEventMask|CWColormap,
				&attr);
	}

	if (!tt->window) {
		printfef(false, "(): WARNING: Couldn't create tooltip window.");
		tooltip_destroy(tt);
		return 0;
	}
	wm_wid_set_info(ps, tt->window, "skippy-xd-em label", _NET_WM_WINDOW_TYPE_TOOLTIP);

	tmp = ps->o.tooltip_border;
	if(! XftColorAllocName(ps->dpy, mw->visual, mw->colormap, tmp, &tt->border))
	{
		printfef(false, "(): WARNING: Invalid color '%s'.\n", tmp);
		tooltip_destroy(tt);
		return 0;
	}

	tmp = ps->o.tooltip_background;
	if(! XftColorAllocName(ps->dpy, mw->visual, mw->colormap, tmp, &tt->background))
	{
		printfef(false, "(): WARNING: Invalid color '%s'.\n", tmp);
		tooltip_destroy(tt);
		return 0;
	}

	tmp = ps->o.tooltip_backgroundHighlight;
	if(! XftColorAllocName(ps->dpy, mw->visual, mw->colormap, tmp, &tt->backgroundHighlight))
	{
		printfef(false, "(): WARNING: Invalid color '%s'.\n", tmp);
		tooltip_destroy(tt);
		return 0;
	}

	tmp_l = alphaconv(ps->o.tooltip_opacity);
	tt->background.color.alpha = tmp_l;
	tt->backgroundHighlight.color.alpha = tmp_l;
	tt->border.color.alpha = tmp_l;
	
	tmp = ps->o.tooltip_text;
	if(! XftColorAllocName(ps->dpy, mw->visual, mw->colormap, tmp, &tt->color))
	{
		printfef(false, "(): WARNING: Couldn't allocate color '%s'.\n", tmp);
		tooltip_destroy(tt);
		return 0;
	}
	
	tmp = ps->o.tooltip_textOutline;
	if(strcasecmp(tmp, "none") != 0)
	{
		if(! XftColorAllocName(ps->dpy, mw->visual, mw->colormap, tmp, &tt->outline))
		{
			printfef(false, "(): WARNING: Couldn't allocate color '%s'.\n", tmp);
			tooltip_destroy(tt);
			return 0;
		}
	}
	
	tt->draw = XftDrawCreate(ps->dpy, tt->window, mw->visual, mw->colormap);
	if(! tt->draw)
	{
		printfef(false, "(): WARNING: Couldn't create Xft draw surface.\n");
		tooltip_destroy(tt);
		return 0;
	}
	
	tt->font = XftFontOpenName(ps->dpy, ps->screen, ps->o.tooltip_font);
	if(! tt->font)
	{
		printfef(false, "(): WARNING: Couldn't open Xft font.\n");
		tooltip_destroy(tt);
		return 0;
	}
	
	tt->font_height = tt->font->ascent + tt->font->descent;
	
	// Set tooltip window input region to empty to prevent disgusting
	// racing situations
	{
		XserverRegion region = XFixesCreateRegion(ps->dpy, NULL, 0);
		XFixesSetWindowShapeRegion(ps->dpy, tt->window, ShapeInput, 0, 0, region);
		XFixesDestroyRegion(ps->dpy, region);
	}

	return tt;
}

void
tooltip_map(Tooltip *tt, ClientWin *cw, const FcChar8 *text, size_t len)
{
	session_t * const ps = tt->mainwin->ps;
	int pad = MAX(ps->o.tooltip_padding, 0);
	int max_box_width = (int)(cw->mini.width * ps->o.tooltip_width);
	int max_text_width = MAX(max_box_width - 8 - 2 * pad, 0);
	FcChar8 *ptr;
	if (!text || len > INT_MAX)
		return;
	FcChar8 *copy = allocchk(malloc(len + 1u));
	memcpy(copy, text, len);
	copy[len] = '\0';

	XftTextExtentsUtf8(ps->dpy, tt->font, copy, (int)len, &tt->extents);

	while (tt->extents.width > max_text_width && len > 3) {
		ptr = copy + len - 1;
		*ptr-- = '\0';
		*ptr-- = '.';
		*ptr-- = '.';
		*ptr-- = '.';
		len--;
		XftTextExtentsUtf8(ps->dpy, tt->font, copy, (int)len, &tt->extents);
	}

	unsigned int new_w = (unsigned int)(tt->extents.width + 8 + 2 * pad);
	unsigned int new_h = (unsigned int)(tt->font_height + 5 + 2 * pad);

	if (tt->mapped && tt->width == new_w && tt->height == new_h
			&& tt->text && tt->text_len == len && memcmp(tt->text, copy, len) == 0) {
		tooltip_move(tt, cw);
		XRaiseWindow(ps->dpy, tt->window);
		free(copy);
		return;
	}

	tt->width = new_w;
	tt->height = new_h;
	XResizeWindow(ps->dpy, tt->window, tt->width, tt->height);
	tooltip_move(tt, cw);

	free(tt->text);
	tt->text = copy;
	tt->text_len = len;
	tt->mapped = true;

	XMapWindow(ps->dpy, tt->window);
	XRaiseWindow(ps->dpy, tt->window);
}

void
tooltip_move(Tooltip *tt, ClientWin *cw) {

	session_t *ps = tt->mainwin->ps;
	int x = ps->o.tooltip_offsetX,
		y = ps->o.tooltip_offsetY;

	x += cw->mini.x + cw->mini.width / 2 - (int)tt->width / 2;
	switch (ps->o.tooltip_position) {
		case TOOLTIP_POS_TOP:
			y += cw->mini.y - (int)tt->height;
			break;
		case TOOLTIP_POS_MID:
			y += cw->mini.y + (cw->mini.height - (int)tt->height) / 2;
			break;
		case TOOLTIP_POS_BOTTOM:
		default:
			y += cw->mini.y + cw->mini.height;
			break;
	}

	int min_x = ps->o.pseudoTrans ? 0 : tt->mainwin->x;
	int min_y = ps->o.pseudoTrans ? 0 : tt->mainwin->y;
	int max_x = MAX(min_x, min_x + tt->mainwin->width - (int)tt->width);
	int max_y = MAX(min_y, min_y + tt->mainwin->height - (int)tt->height);
	x = MIN(MAX(min_x, x), max_x);
	y = MIN(MAX(min_y, y), max_y);

	XMoveWindow(tt->mainwin->ps->dpy, tt->window, x, y);
}

void
tooltip_unmap(Tooltip *tt)
{
	if (!tt)
		return;
	if (tt->mapped)
		XUnmapWindow(tt->mainwin->ps->dpy, tt->window);
	tt->mapped = false;
	if(tt->text)
		free(tt->text);
	tt->text = 0;
	tt->text_len = 0;
}

void
tooltip_draw(Tooltip *tt, bool focused)
{
	if (!tt || !tt->text)
		return;

	session_t *ps = tt->mainwin->ps;
	int pad = MAX(ps->o.tooltip_padding, 0);

	XftDrawRect(tt->draw, &tt->border, 0, 0, tt->width, 1);
	XftDrawRect(tt->draw, &tt->border, 0, 1, 1, tt->height - 2);
	XftDrawRect(tt->draw, &tt->border, 0, tt->height - 1, tt->width, 1);
	XftDrawRect(tt->draw, &tt->border, tt->width - 1, 1, 1, tt->height - 2);

	if (focused)
		XftDrawRect(tt->draw, &tt->backgroundHighlight, 1, 1, tt->width - 2, tt->height - 2);
	else
		XftDrawRect(tt->draw, &tt->background, 1, 1, tt->width - 2, tt->height - 2);

	int base_x = 4 + pad;
	int base_y = 1 + pad + tt->extents.y + (tt->font_height - tt->extents.y) / 2;

	if (tt->outline.pixel != None) {
		for (int dx = -1; dx <= 1; dx++) {
			for (int dy = -1; dy <= 1; dy++) {
				if (dx == 0 && dy == 0)
					continue;
				XftDrawStringUtf8(tt->draw, &tt->outline, tt->font,
						base_x + dx, base_y + dy,
						tt->text, (int)tt->text_len);
			}
		}
	}

	XftDrawStringUtf8(tt->draw, &tt->color, tt->font,
			base_x, base_y,
			tt->text, (int)tt->text_len);
}

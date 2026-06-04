/****************************************************************************

    AZR-3 - An organ synth

    Copyright (C) 2006-2007 Lars Luthman <lars.luthman@gmail.com>

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as published
    by the Free Software Foundation.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 01222-1307  USA

****************************************************************************/

#ifndef KNOB_HPP
#define KNOB_HPP

#include <gtkmm.h>


/** A simple widget that represents a knob. */
class Knob : public Gtk::DrawingArea {
public:

  Knob(float min, float max, float value,
       float dmin, float dmax, bool decimal);

  void set_value(float value);

  Glib::RefPtr<Gtk::Adjustment> get_adjustment();

protected:

  void on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height);
  bool on_scroll(double dx, double dy);
  void on_pressed(int n_press, double x, double y);
  void on_released(int n_press, double x, double y);
  void on_motion(double x, double y);

  void draw_digits(const Cairo::RefPtr<Cairo::Context>& cr);
  void draw_digit(const Cairo::RefPtr<Cairo::Context>& cr, int xoffset, int digit);

  Glib::RefPtr<Gtk::Adjustment> m_adj;
  Glib::RefPtr<Gdk::Pixbuf> m_knob_pixbuf;   // cknob.png sprite sheet
  Glib::RefPtr<Gdk::Pixbuf> m_dig_pixbuf;    // num_yellow.png digit sprites
  int m_click_offset;
  float m_value_offset;
  bool m_dragging = false;
  float m_dmin;
  float m_dmax;
  bool m_decimal;
};


#endif

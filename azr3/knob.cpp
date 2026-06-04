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

#include "knob.hpp"


using namespace Glib;
using namespace std;


Knob::Knob(float min, float max, float value,
           float dmin, float dmax, bool decimal)
  : m_adj(Gtk::Adjustment::create(value, min, max)),
    m_click_offset(0),
    m_value_offset(0),
    m_dmin(dmin),
    m_dmax(dmax),
    m_decimal(decimal) {

  if (m_dmax >= 1000)
    m_decimal = false;

  set_size_request(44, 44);

  // Load sprite sheets
  try {
    m_knob_pixbuf = Gdk::Pixbuf::create_from_file(DATADIR "/cknob.png");
  } catch (...) {
    m_knob_pixbuf.reset();
  }
  try {
    m_dig_pixbuf = Gdk::Pixbuf::create_from_file(DATADIR "/num_yellow.png");
  } catch (...) {
    m_dig_pixbuf.reset();
  }

  m_adj->signal_value_changed().connect(sigc::mem_fun(*this, &Knob::queue_draw));

  set_draw_func(sigc::mem_fun(*this, &Knob::on_draw));

  // Scroll controller
  auto scroll_ctrl = Gtk::EventControllerScroll::create();
  scroll_ctrl->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  scroll_ctrl->signal_scroll().connect(sigc::mem_fun(*this, &Knob::on_scroll), false);
  add_controller(scroll_ctrl);

  // Button press/release controller — released() clears m_dragging so motion is ignored on hover
  auto click_ctrl = Gtk::GestureClick::create();
  click_ctrl->signal_pressed().connect(sigc::mem_fun(*this, &Knob::on_pressed));
  click_ctrl->signal_released().connect(sigc::mem_fun(*this, &Knob::on_released));
  add_controller(click_ctrl);

  // Motion controller
  auto motion_ctrl = Gtk::EventControllerMotion::create();
  motion_ctrl->signal_motion().connect(sigc::mem_fun(*this, &Knob::on_motion));
  add_controller(motion_ctrl);
}


void Knob::set_value(float value) {
  m_adj->set_value(value);
}


Glib::RefPtr<Gtk::Adjustment> Knob::get_adjustment() {
  return m_adj;
}


void Knob::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height) {
  float value = (m_adj->get_value() - m_adj->get_lower()) /
    (m_adj->get_upper() - m_adj->get_lower());
  value = value < 0 ? 0 : value;
  value = value > 1 ? 1 : value;
  int frame = int(40 * value);

  if (m_knob_pixbuf) {
    // cknob.png is a vertical sprite sheet: 44 wide, 44*41 tall, 41 frames
    // Each frame is 44x44 pixels
    int src_y = frame * 44;
    cr->save();
    Gdk::Cairo::set_source_pixbuf(cr, m_knob_pixbuf, 0, -src_y);
    std::dynamic_pointer_cast<Cairo::SurfacePattern>(cr->get_source())
        ->set_filter(Cairo::SurfacePattern::Filter::BILINEAR);
    cr->rectangle(0, 0, 44, 44);
    cr->clip();
    cr->paint();
    cr->restore();
  }

  draw_digits(cr);
}


void Knob::on_motion(double x, double y) {
  if (!m_dragging)
    return;
  float value = m_value_offset + ((m_click_offset - (int)y) / 200.0) *
    (m_adj->get_upper() - m_adj->get_lower());
  value = value < m_adj->get_lower() ? m_adj->get_lower() : value;
  value = value > m_adj->get_upper() ? m_adj->get_upper() : value;
  m_adj->set_value(value);
}


void Knob::on_pressed(int n_press, double x, double y) {
  m_dragging = true;
  m_click_offset = (int)y;
  m_value_offset = m_adj->get_value();
}


void Knob::on_released(int n_press, double x, double y) {
  m_dragging = false;
}


void Knob::draw_digits(const Cairo::RefPtr<Cairo::Context>& cr) {
  int xoffset = 7;
  if (m_dmax >= 1000)
    xoffset += 5;

  float dvalue = (m_adj->get_value() - m_adj->get_lower()) /
    (m_adj->get_upper() - m_adj->get_lower());
  dvalue *= (m_dmax - m_dmin);
  dvalue += m_dmin;

  if (dvalue >= 1000)
    draw_digit(cr, xoffset, int(dvalue) / 1000);
  xoffset += 5;
  if (dvalue >= 100)
    draw_digit(cr, xoffset, (int(dvalue) / 100) % 10);
  xoffset += 5;
  if (dvalue >= 10)
    draw_digit(cr, xoffset, (int(dvalue) / 10) % 10);
  xoffset += 5;
  draw_digit(cr, xoffset, int(dvalue) % 10);
  if (m_decimal) {
    draw_digit(cr, xoffset, 10);
    xoffset += 5;
    draw_digit(cr, xoffset, int(dvalue * 10) % 10);
  }
}


void Knob::draw_digit(const Cairo::RefPtr<Cairo::Context>& cr,
                      int xoffset, int digit) {
  if (!m_dig_pixbuf)
    return;

  // num_yellow.png: each digit is 5x7 pixels, arranged vertically
  // digit 0-9 at y=digit*7, digit 10 (decimal point) at y=70
  int src_y = digit * 7;
  int dest_y = 18 + (digit < 10 ? 0 : 1);
  int src_height = (digit < 10 ? 7 : 6);

  // Draw sub-region: offset pixbuf origin so that src_x,src_y maps to dest_x,dest_y
  cr->save();
  Gdk::Cairo::set_source_pixbuf(cr, m_dig_pixbuf,
                                 (double)(xoffset - 0),
                                 (double)(dest_y - src_y));
  std::dynamic_pointer_cast<Cairo::SurfacePattern>(cr->get_source())
      ->set_filter(Cairo::SurfacePattern::Filter::BILINEAR);
  cr->rectangle(xoffset, dest_y, 5, src_height);
  cr->clip();
  cr->paint();
  cr->restore();
}


bool Knob::on_scroll(double dx, double dy) {
  // dy < 0 means scroll up, dy > 0 means scroll down
  if (dy < 0)
    m_adj->set_value(m_adj->get_value() +
                     (m_adj->get_upper() - m_adj->get_lower()) / 30);
  else if (dy > 0)
    m_adj->set_value(m_adj->get_value() -
                     (m_adj->get_upper() - m_adj->get_lower()) / 30);
  return true;
}

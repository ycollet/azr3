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

#include "drawbar.hpp"


using namespace Glib;
using namespace std;


Drawbar::Drawbar(float min, float max, float value, Type type)
  : m_adj(Gtk::Adjustment::create(value, min, max)),
    m_click_offset(0),
    m_value_offset(0),
    m_type(type) {

  set_size_request(22, 150);

  // Load the appropriate pixbuf
  string filename = DATADIR "/dbblack.png";
  if (m_type == White)
    filename = DATADIR "/dbwhite.png";
  else if (m_type == Brown)
    filename = DATADIR "/dbbrown.png";
  try {
    m_pixbuf = Gdk::Pixbuf::create_from_file(filename);
  } catch (...) {
    m_pixbuf.reset();
  }

  m_adj->signal_value_changed().connect(sigc::mem_fun(*this, &Drawbar::queue_draw));

  set_draw_func(sigc::mem_fun(*this, &Drawbar::on_draw));

  // Scroll controller
  auto scroll_ctrl = Gtk::EventControllerScroll::create();
  scroll_ctrl->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  scroll_ctrl->signal_scroll().connect(sigc::mem_fun(*this, &Drawbar::on_scroll), false);
  add_controller(scroll_ctrl);

  // Button press/release controller — released() clears m_dragging so motion is ignored on hover
  auto click_ctrl = Gtk::GestureClick::create();
  click_ctrl->signal_pressed().connect(sigc::mem_fun(*this, &Drawbar::on_pressed));
  click_ctrl->signal_released().connect(sigc::mem_fun(*this, &Drawbar::on_released));
  add_controller(click_ctrl);

  // Motion controller
  auto motion_ctrl = Gtk::EventControllerMotion::create();
  motion_ctrl->signal_motion().connect(sigc::mem_fun(*this, &Drawbar::on_motion));
  add_controller(motion_ctrl);
}


void Drawbar::set_value(float value) {
  m_adj->set_value(value);
}


Glib::RefPtr<Gtk::Adjustment> Drawbar::get_adjustment() {
  return m_adj;
}


void Drawbar::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height) {
  if (!m_pixbuf)
    return;

  float value = (m_adj->get_value() - m_adj->get_lower()) /
    (m_adj->get_upper() - m_adj->get_lower());
  value = value < 0 ? 0 : value;
  value = value > 1 ? 1 : value;
  int offset = int(120 * value);   // 0..120

  // Original: draw_drawable(gc, m_pixmap, 0, 120 - offset, 0, 0, 22, 150 - (120 - offset))
  // src_y = 120 - offset, src_height = 150 - (120 - offset) = 30 + offset
  int src_y = 120 - offset;
  int draw_height = 30 + offset;

  cr->save();
  Gdk::Cairo::set_source_pixbuf(cr, m_pixbuf, 0, -(double)src_y);
  std::dynamic_pointer_cast<Cairo::SurfacePattern>(cr->get_source())
      ->set_filter(Cairo::SurfacePattern::Filter::BILINEAR);
  cr->rectangle(0, 0, 22, draw_height);
  cr->clip();
  cr->paint();
  cr->restore();
}


void Drawbar::on_motion(double x, double y) {
  if (!m_dragging)
    return;
  float value = m_value_offset + ((m_click_offset - (int)y) / -120.0) *
    (m_adj->get_upper() - m_adj->get_lower());
  value = value < m_adj->get_lower() ? m_adj->get_lower() : value;
  value = value > m_adj->get_upper() ? m_adj->get_upper() : value;
  m_adj->set_value(value);
}


void Drawbar::on_pressed(int n_press, double x, double y) {
  m_dragging = true;
  m_click_offset = (int)y;
  m_value_offset = m_adj->get_value();
}


void Drawbar::on_released(int n_press, double x, double y) {
  m_dragging = false;
}


bool Drawbar::on_scroll(double dx, double dy) {
  // Original: scroll UP decreases value, DOWN increases value (drawbar convention)
  if (dy < 0)
    m_adj->set_value(m_adj->get_value() -
                     (m_adj->get_upper() - m_adj->get_lower()) / 30);
  else if (dy > 0)
    m_adj->set_value(m_adj->get_value() +
                     (m_adj->get_upper() - m_adj->get_lower()) / 30);
  return true;
}

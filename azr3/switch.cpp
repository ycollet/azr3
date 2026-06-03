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

#include "switch.hpp"


using namespace Glib;
using namespace std;


Switch::Switch(Type type)
  : m_adj(Gtk::Adjustment::create(0, 0, 1)),
    m_type(type) {

  if (m_type == BigRed) {
    m_width = 15;
    m_height = 28;
  }
  else if (m_type == Green) {
    m_width = 25;
    m_height = 11;
  }
  else if (m_type == Mini) {
    m_width = 11;
    m_height = 12;
  }
  set_size_request(m_width, m_height);

  // Load the appropriate pixbuf
  string filename;
  if (m_type == BigRed)
    filename = DATADIR "/vonoff.png";
  else if (m_type == Green)
    filename = DATADIR "/onoffgreen.png";
  else if (m_type == Mini)
    filename = DATADIR "/minioffon.png";
  try {
    m_pixbuf = Gdk::Pixbuf::create_from_file(filename);
  } catch (...) {
    m_pixbuf.reset();
  }

  m_adj->signal_value_changed().connect(sigc::mem_fun(*this, &Switch::queue_draw));

  set_draw_func(sigc::mem_fun(*this, &Switch::on_draw));

  // Button press controller
  auto click_ctrl = Gtk::GestureClick::create();
  click_ctrl->signal_pressed().connect(sigc::mem_fun(*this, &Switch::on_pressed));
  add_controller(click_ctrl);

  // Scroll controller
  auto scroll_ctrl = Gtk::EventControllerScroll::create();
  scroll_ctrl->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  scroll_ctrl->signal_scroll().connect(sigc::mem_fun(*this, &Switch::on_scroll), false);
  add_controller(scroll_ctrl);
}


void Switch::set_value(float value) {
  m_adj->set_value(value);
}


Glib::RefPtr<Gtk::Adjustment> Switch::get_adjustment() {
  return m_adj;
}


void Switch::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height) {
  if (!m_pixbuf)
    return;

  int yoffset = 0;
  if (m_adj->get_value() > 0.5)
    yoffset = m_height;

  // Draw the appropriate half of the sprite sheet (two frames stacked vertically)
  cr->save();
  Gdk::Cairo::set_source_pixbuf(cr, m_pixbuf, 0, -(double)yoffset);
  std::dynamic_pointer_cast<Cairo::SurfacePattern>(cr->get_source())
      ->set_filter(Cairo::SurfacePattern::Filter::BILINEAR);
  cr->rectangle(0, 0, m_width, m_height);
  cr->clip();
  cr->paint();
  cr->restore();
}


void Switch::on_pressed(int n_press, double x, double y) {
  m_adj->set_value(m_adj->get_value() < 0.5 ? 1 : 0);
}


bool Switch::on_scroll(double dx, double dy) {
  if (dy < 0)
    m_adj->set_value(1);
  else if (dy > 0)
    m_adj->set_value(0);
  return true;
}

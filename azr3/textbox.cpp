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

#include <pango/pangocairo.h>

#include "textbox.hpp"


using namespace std;
using namespace Glib;


Textbox::Textbox(int width, int height, int lines)
  : m_width(width),
    m_height(height),
    m_strings(lines) {

  set_string(0, "AZR-3 JACK");
  set_size_request(width, height);

  set_draw_func(sigc::mem_fun(*this, &Textbox::on_draw));

  // Scroll controller
  auto scroll_ctrl = Gtk::EventControllerScroll::create();
  scroll_ctrl->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  scroll_ctrl->signal_scroll().connect(sigc::mem_fun(*this, &Textbox::on_scroll), false);
  add_controller(scroll_ctrl);
}


void Textbox::set_string(unsigned line, const std::string& str) {
  if (line < m_strings.size()) {
    m_strings[line] = str;
    queue_draw();
  }
}


void Textbox::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height) {
  cr->set_source_rgb(0, 0, 0);
  cr->paint();
  cr->set_source_rgb(1.0, 1.0, 0.76);

  auto* cairo_ctx = cr->cobj();
  if (!cairo_ctx) return;

  // Create the Pango layout once; on subsequent draws just sync it to the
  // current Cairo context (pango_cairo_update_layout is much cheaper than
  // allocating a new layout each frame).
  if (!m_layout) {
    m_layout = Glib::wrap(pango_cairo_create_layout(cairo_ctx), false);
    if (m_layout) {
      Pango::FontDescription fd("courier,monaco,monospace bold");
      pango_font_description_set_absolute_size(fd.gobj(), 10 * PANGO_SCALE);
      m_layout->set_font_description(fd);
    }
  } else {
    pango_cairo_update_layout(cairo_ctx, m_layout->gobj());
  }

  int line_height = m_height / (int)m_strings.size();

  if (m_layout) {
    for (unsigned i = 0; i < m_strings.size(); ++i) {
      m_layout->set_text(m_strings[i]);
      cr->move_to(0, i * line_height);
      m_layout->show_in_cairo_context(cr);
    }
  } else {
    // Fallback: Cairo toy font when Pango layout creation failed.
    cr->set_font_size(9.0);
    for (unsigned i = 0; i < m_strings.size(); ++i) {
      cr->move_to(2, (i + 1) * line_height - 2);
      cr->show_text(m_strings[i]);
    }
  }
}


bool Textbox::on_scroll(double dx, double dy) {
  // We don't know the y position from a scroll event controller in gtkmm4.
  // Emit line 0 (program scroll) since the y coordinate is unavailable.
  signal_scroll_display(0, dy);
  return true;
}

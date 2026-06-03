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

#include <cassert>
#include <iomanip>
#include <sstream>

#include <gtkmm.h>

#include "azr3gui.hpp"


using namespace Glib;
using namespace std;
using namespace sigc;


// ---------------------------------------------------------------------------
// AZR3GUI constructor
// ---------------------------------------------------------------------------

AZR3GUI::AZR3GUI()
  : Gtk::Box(Gtk::Orientation::HORIZONTAL),
    m_showing_fx_controls(true),
    m_current_program(0),
    m_splitkey(0),
    m_adj(kNumControls) {

  // Load panel background pixbufs
  m_panel_pixbuf = pixbuf_from_file(DATADIR "/panelfx.png");
  m_voice_pixbuf = pixbuf_from_file(DATADIR "/voice.png");

  // Set backgrounds on the PixbufFixed containers
  m_fbox.set_background_pixbuf(m_panel_pixbuf);
  m_vbox.set_background_pixbuf(m_voice_pixbuf);

  // Size the fixed containers to match their background images
  if (m_panel_pixbuf)
    m_fbox.set_size_request(m_panel_pixbuf->get_width(),
                             m_panel_pixbuf->get_height());
  if (m_voice_pixbuf)
    m_vbox.set_size_request(m_voice_pixbuf->get_width(),
                             m_voice_pixbuf->get_height());

  // The voice panel overlays the bottom 101px of the fx panel (449-101=348)
  m_fbox.put(m_vbox, 0, 348);
  m_vbox.set_visible(false);  // start in FX mode; voice panel hidden
  m_voice_widgets.push_back(&m_vbox);

  // add the display
  m_tbox = add_textbox(m_fbox, m_panel_pixbuf, 391, 19, 3, 140, 39);
  m_splitpoint_adj = Gtk::Adjustment::create(0, 0, 1);
  m_adj[n_splitpoint] = m_splitpoint_adj;
  m_splitpoint_adj->signal_value_changed().
    connect(sigc::mem_fun(*this, &AZR3GUI::splitpoint_changed));

  // Connect scroll on textbox
  m_tbox->signal_scroll_display.
    connect(sigc::mem_fun(*this, &AZR3GUI::display_scroll));

  // keyboard split switch (not associated with any port index, use size_t max)
  m_splitswitch = add_switch(m_fbox, ~size_t(0), 537, 49, Switch::Mini);
  m_splitswitch->get_adjustment()->signal_value_changed().
    connect(sigc::mem_fun(*this, &AZR3GUI::splitbox_clicked));

  // upper knobs
  add_switch(m_fbox, n_mono, 61, 105, Switch::Mini);
  add_knob(m_fbox, m_panel_pixbuf, n_click, 0, 1, 0.5, 88, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_bender, 0, 1, 0.5, 132, 88, 0, 12, false);
  add_knob(m_fbox, m_panel_pixbuf, n_sustain, 0, 1, 0.5, 176, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_shape, 0, 1, 0.5, 220, 88, 1, 6, false);
  add_knob(m_fbox, m_panel_pixbuf, n_perc, 0, 1, 0.5, 308, 88, 0, 10, false);
  add_knob(m_fbox, m_panel_pixbuf, n_percvol, 0, 1, 0.5, 352, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_percfade, 0, 1, 0.5, 396, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_vol1, 0, 1, 0.5, 484, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_vol2, 0, 1, 0.5, 528, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_vol3, 0, 1, 0.5, 572, 88, 0, 100, false);
  add_knob(m_fbox, m_panel_pixbuf, n_master, 0, 1, 0.5, 616, 88, 0, 100, false);

  // perc and sustain switches
  add_switch(m_fbox, n_1_perc, 16, 173, Switch::Mini);
  add_switch(m_fbox, n_2_perc, 279, 173, Switch::Mini);
  add_switch(m_fbox, n_3_perc, 542, 173, Switch::Mini);
  add_switch(m_fbox, n_1_sustain, 16, 214, Switch::Mini);
  add_switch(m_fbox, n_2_sustain, 279, 214, Switch::Mini);
  add_switch(m_fbox, n_3_sustain, 542, 214, Switch::Mini);

  // drawbars for channel 1
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db1, 0, 1, 0.5, 42, 159, Drawbar::Brown);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db2, 0, 1, 0.5, 66, 159, Drawbar::Brown);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db3, 0, 1, 0.5, 90, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db4, 0, 1, 0.5, 114, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db5, 0, 1, 0.5, 138, 159, Drawbar::Black);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db6, 0, 1, 0.5, 162, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db7, 0, 1, 0.5, 186, 159, Drawbar::Black);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db8, 0, 1, 0.5, 210, 159, Drawbar::Black);
  add_drawbar(m_fbox, m_panel_pixbuf, n_1_db9, 0, 1, 0.5, 234, 159, Drawbar::White);

  // drawbars for channel 2
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db1, 0, 1, 0.5, 306, 159, Drawbar::Brown);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db2, 0, 1, 0.5, 330, 159, Drawbar::Brown);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db3, 0, 1, 0.5, 354, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db4, 0, 1, 0.5, 378, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db5, 0, 1, 0.5, 402, 159, Drawbar::Black);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db6, 0, 1, 0.5, 426, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db7, 0, 1, 0.5, 450, 159, Drawbar::Black);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db8, 0, 1, 0.5, 474, 159, Drawbar::Black);
  add_drawbar(m_fbox, m_panel_pixbuf, n_2_db9, 0, 1, 0.5, 498, 159, Drawbar::White);

  // drawbars for channel 3
  add_drawbar(m_fbox, m_panel_pixbuf, n_3_db1, 0, 1, 0.5, 570, 159, Drawbar::Brown);
  add_drawbar(m_fbox, m_panel_pixbuf, n_3_db2, 0, 1, 0.5, 594, 159, Drawbar::Brown);
  add_drawbar(m_fbox, m_panel_pixbuf, n_3_db3, 0, 1, 0.5, 618, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_3_db4, 0, 1, 0.5, 642, 159, Drawbar::White);
  add_drawbar(m_fbox, m_panel_pixbuf, n_3_db5, 0, 1, 0.5, 666, 159, Drawbar::Black);

  // mode switcher (click to show fx panel)
  {
    Gtk::Widget* eb = add_clickbox(m_fbox, 14, 319, 14, 44);
    auto ctrl = Gtk::GestureClick::create();
    ctrl->signal_pressed().connect([this](int, double, double) {
      change_mode(false, m_fbox);
    });
    eb->add_controller(ctrl);
    m_fx_widgets.push_back(eb);
  }

  // Mr Valve controls
  m_fx_widgets.push_back(add_switch(m_fbox, n_mrvalve, 39, 332, Switch::Green));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_drive,
                                   0, 1, 0.5, 44, 352, 0, 100, false));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_set,
                                   0, 1, 0.5, 88, 352, 0, 100, false));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_tone, 0,
                                   1, 0.5, 132, 352, 300, 3500, false));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_mix, 0, 1,
                                   0.5, 176, 352, 0, 100, false));

  // Speaker controls
  m_fx_widgets.push_back(add_switch(m_fbox, n_speakers, 302, 332, Switch::Green));
  m_fx_widgets.push_back(add_switch(m_fbox, n_speed, 323, 356, Switch::BigRed));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_l_slow,
                                   0, 1, 0.5, 352, 352, 0, 10, true));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_l_fast,
                                   0, 1, 0.5, 396, 352, 0, 10, true));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_u_slow,
                                   0, 1, 0.5, 440, 352, 0, 10, true));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_u_fast,
                                   0, 1, 0.5, 484, 352, 0, 10, true));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_belt,
                                   0, 1, 0.5, 528, 352, 0, 100, false));
  m_fx_widgets.push_back(add_knob(m_fbox, m_panel_pixbuf, n_spread,
                                   0, 1, 0.5, 572, 352, 0, 100, false));
  m_fx_widgets.push_back(add_switch(m_fbox, n_complex, 443, 331, Switch::Mini));
  m_fx_widgets.push_back(add_switch(m_fbox, n_pedalspeed, 510, 331, Switch::Mini));

  // mode switcher 2 (click to show voice panel)
  {
    Gtk::Widget* eb2 = add_clickbox(m_vbox, 14, 53, 14, 44);
    auto ctrl = Gtk::GestureClick::create();
    ctrl->signal_pressed().connect([this](int, double, double) {
      change_mode(true, m_fbox);
    });
    eb2->add_controller(ctrl);
  }

  // vibrato controls
  add_switch(m_vbox, n_1_vibrato, 39, 17, Switch::Green);
  add_knob(m_vbox, m_voice_pixbuf, n_1_vstrength, 0, 1, 0.5, 88, 37, 0, 100, false);
  add_knob(m_vbox, m_voice_pixbuf, n_1_vmix, 0, 1, 0.5, 176, 37, 0, 100, false);
  add_switch(m_vbox, n_2_vibrato, 302, 17, Switch::Green);
  add_knob(m_vbox, m_voice_pixbuf, n_2_vstrength, 0, 1, 0.5, 352, 37, 0, 100, false);
  add_knob(m_vbox, m_voice_pixbuf, n_2_vmix, 0, 1, 0.5, 440, 37, 0, 100, false);

  append(m_fbox);

  splitpoint_changed();
}


void AZR3GUI::set_control(uint32_t port, float value) {
  if (port < m_adj.size() && m_adj[port])
    m_adj[port]->set_value(value);
}


void AZR3GUI::add_program(unsigned char number, const char* name) {
  m_programs[number] = name;
  update_program_menu();
}


void AZR3GUI::remove_program(unsigned char number) {
  std::map<int, string>::iterator iter = m_programs.find(number);
  if (iter != m_programs.end()) {
    m_programs.erase(iter);
    update_program_menu();
  }
}


void AZR3GUI::set_program(unsigned char number) {
  std::map<int, string>::const_iterator iter = m_programs.find(number);
  ostringstream oss;
  oss << "AZR-3 JACK P" << setw(2) << setfill('0') << int(number);
  m_tbox->set_string(0, oss.str());
  if (iter != m_programs.end())
    m_tbox->set_string(1, iter->second.substr(0, 23));
  m_current_program = number;
}


void AZR3GUI::clear_programs() {
  if (m_programs.size() > 0) {
    m_programs.clear();
    update_program_menu();
  }
}


Glib::RefPtr<Gdk::Pixbuf> AZR3GUI::pixbuf_from_file(const std::string& file) {
  try {
    return Gdk::Pixbuf::create_from_file(file);
  } catch (...) {
    return Glib::RefPtr<Gdk::Pixbuf>();
  }
}


void AZR3GUI::control_changed(uint32_t index, float new_value) {
  signal_set_control(index, new_value);
}


void AZR3GUI::program_changed(int program) {
  signal_set_program(program);
}


string AZR3GUI::note2str(long note) {
  note = (note < 0 ? 0 : note > 127 ? 127 : note);
  static const char* names[] = {
    "C ", "C#", "D ", "D#", "E ", "F ",
    "F#", "G ", "G#", "A ", "A#", "B "
  };
  return string(names[note % 12]) + std::to_string(note / 12);
}


void AZR3GUI::splitbox_clicked() {
  if (m_splitswitch->get_adjustment()->get_value() < 0.5)
    m_splitpoint_adj->set_value(0);
  else
    m_splitpoint_adj->set_value(m_splitkey / 128.0);
}


Knob* AZR3GUI::add_knob(PixbufFixed& fbox, Glib::RefPtr<Gdk::Pixbuf>& pm, size_t port,
                         float min, float max, float value,
                         int xoffset, int yoffset,
                         float dmin, float dmax, bool decimal) {
  Knob* knob = Gtk::make_managed<Knob>(min, max, value, dmin, dmax, decimal);
  fbox.put(*knob, xoffset, yoffset);
  if (port < m_adj.size()) {
    knob->get_adjustment()->signal_value_changed().
      connect([this, port, knob]() {
        control_changed(port, knob->get_adjustment()->get_value());
      });
    assert(!m_adj[port]);
    m_adj[port] = knob->get_adjustment();
  }
  return knob;
}


Drawbar* AZR3GUI::add_drawbar(PixbufFixed& fbox, Glib::RefPtr<Gdk::Pixbuf>& pm, size_t port,
                               float min, float max, float value,
                               int xoffset, int yoffset,
                               Drawbar::Type type) {
  Drawbar* db = Gtk::make_managed<Drawbar>(min, max, value, type);
  fbox.put(*db, xoffset, yoffset);
  if (port < m_adj.size()) {
    db->get_adjustment()->signal_value_changed().
      connect([this, port, db]() {
        control_changed(port, db->get_adjustment()->get_value());
      });
    assert(!m_adj[port]);
    m_adj[port] = db->get_adjustment();
  }
  return db;
}


Switch* AZR3GUI::add_switch(PixbufFixed& fbox, size_t port,
                             int xoffset, int yoffset, Switch::Type type) {
  Switch* sw = Gtk::make_managed<Switch>(type);
  fbox.put(*sw, xoffset, yoffset);
  if (port < m_adj.size()) {
    sw->get_adjustment()->signal_value_changed().
      connect([this, port, sw]() {
        control_changed(port, sw->get_adjustment()->get_value());
      });
    assert(!m_adj[port]);
    m_adj[port] = sw->get_adjustment();
  }
  return sw;
}


Gtk::Widget* AZR3GUI::add_clickbox(PixbufFixed& fbox, int xoffset, int yoffset,
                                    int width, int height) {
  // In gtkmm4, EventBox is gone. Use a transparent DrawingArea as a click target.
  auto* da = Gtk::make_managed<Gtk::DrawingArea>();
  da->set_size_request(width, height);
  fbox.put(*da, xoffset, yoffset);
  return da;
}


Textbox* AZR3GUI::add_textbox(PixbufFixed& fbox, Glib::RefPtr<Gdk::Pixbuf>& pm,
                               int xoffset, int yoffset, int lines,
                               int width, int height) {
  Textbox* tb = Gtk::make_managed<Textbox>(width, height, lines);
  fbox.put(*tb, xoffset, yoffset);
  return tb;
}


bool AZR3GUI::change_mode(bool fx_mode, PixbufFixed& fbox) {
  if (fx_mode == m_showing_fx_controls)
    return true;
  for (auto* w : m_fx_widgets)
    w->set_visible(fx_mode);
  m_vbox.set_visible(!fx_mode);
  m_showing_fx_controls = fx_mode;
  return true;
}


void AZR3GUI::splitpoint_changed() {
  float value = m_adj[n_splitpoint]->get_value();
  int key = int(value * 128);
  if (key <= 0 || key >= 128) {
    m_tbox->set_string(2, "Keyboard split OFF");
    m_splitswitch->get_adjustment()->set_value(0);
  }
  else {
    m_splitkey = key;
    m_tbox->set_string(2, string("Splitpoint: ") + note2str(key));
    m_splitswitch->get_adjustment()->set_value(1);
  }
  control_changed(n_splitpoint, value);
}


void AZR3GUI::update_program_menu() {
  // Stub — menu management is simplified in the gtkmm4 version
}


void AZR3GUI::update_split_menu() {
  // Stub
}


void AZR3GUI::display_scroll(int line, double dy) {
  if (line < 2) {
    std::map<int, string>::const_iterator iter =
      m_programs.find(m_current_program);
    if (iter == m_programs.end())
      iter = m_programs.begin();
    if (iter != m_programs.end()) {
      if (dy < 0) {  // scroll up = next program
        ++iter;
        iter = (iter == m_programs.end() ? m_programs.begin() : iter);
        signal_set_program(iter->first);
      }
      else if (dy > 0) {  // scroll down = prev program
        if (iter == m_programs.begin())
          for (unsigned i = 0; i < m_programs.size() - 1; ++i, ++iter);
        else
          --iter;
        signal_set_program(iter->first);
      }
    }
  }
  else {
    int oldsplitkey = m_splitkey;
    if (m_splitswitch->get_adjustment()->get_value() < 0.5)
      m_splitkey = 0;
    if (dy < 0)
      m_splitkey = (m_splitkey + 1) % 128;
    else if (dy > 0)
      m_splitkey = (m_splitkey - 1) % 128;
    while (m_splitkey < 0)
      m_splitkey += 128;
    if (oldsplitkey != m_splitkey)
      m_splitpoint_adj->set_value(m_splitkey / 128.0);
  }
}


void AZR3GUI::save_program() {
  // Build a dialog for saving programs
  auto dlg = Gtk::make_managed<Gtk::Dialog>("Save program", true);
  dlg->add_button("Cancel", Gtk::ResponseType::CANCEL);
  dlg->add_button("OK", Gtk::ResponseType::OK);

  auto grid = Gtk::make_managed<Gtk::Grid>();
  grid->set_column_spacing(3);
  grid->set_row_spacing(3);
  grid->set_margin(3);

  auto lbl1 = Gtk::make_managed<Gtk::Label>("Name:");
  auto lbl2 = Gtk::make_managed<Gtk::Label>("Number:");
  auto ent  = Gtk::make_managed<Gtk::Entry>();
  ent->set_max_length(23);

  auto adj = Gtk::Adjustment::create(0, 0, 127, 1, 10, 0);
  auto spb = Gtk::make_managed<Gtk::SpinButton>(adj);
  spb->set_value(m_current_program);

  grid->attach(*lbl1, 0, 0, 1, 1);
  grid->attach(*lbl2, 0, 1, 1, 1);
  grid->attach(*ent,  1, 0, 1, 1);
  grid->attach(*spb,  1, 1, 1, 1);

  dlg->get_content_area()->append(*grid);
  dlg->show();

  dlg->signal_response().connect([this, dlg, ent, adj](int response) {
    if (response == Gtk::ResponseType::OK) {
      unsigned char num = (unsigned char)adj->get_value();
      if (m_programs.find(num) != m_programs.end()) {
        auto msg = Gtk::make_managed<Gtk::MessageDialog>(
          *dynamic_cast<Gtk::Window*>(dlg->get_root()),
          "There is already a program with this number. "
          "Are you sure that you want to overwrite it?",
          false, Gtk::MessageType::QUESTION,
          Gtk::ButtonsType::YES_NO, true);
        msg->signal_response().connect([this, msg, dlg, ent, adj](int r) {
          msg->close();
          if (r == Gtk::ResponseType::YES) {
            signal_save_program(adj->get_value(), ent->get_text());
            dlg->close();
          }
        });
        msg->show();
        return;
      }
      signal_save_program(adj->get_value(), ent->get_text());
    }
    dlg->close();
  });
}

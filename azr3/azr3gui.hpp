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

#ifndef AZR3_GTK_HPP
#define AZR3_GTK_HPP

#include <stdint.h>
#include <vector>

#include <gtkmm.h>

#include "drawbar.hpp"
#include "knob.hpp"
#include "switch.hpp"
#include "globals.hpp"
#include "textbox.hpp"


/** A Gtk::Fixed subclass that draws a Pixbuf as its background. */
class PixbufFixed : public Gtk::Fixed {
public:
  PixbufFixed() = default;

  void set_background_pixbuf(Glib::RefPtr<Gdk::Pixbuf> pb) {
    m_pixbuf = pb;
  }

protected:
  void snapshot_vfunc(const Glib::RefPtr<Gtk::Snapshot>& snapshot) override {
    if (m_pixbuf) {
      // Use Gdk::Texture for clean pixbuf rendering in snapshot
      auto texture = Gdk::Texture::create_for_pixbuf(m_pixbuf);
      Gdk::Graphene::Rect bounds(0.0f, 0.0f,
                                  (float)get_width(),
                                  (float)get_height());
      snapshot->append_texture(texture, bounds);
    }
    // MUST call parent to render child widgets on top
    Gtk::Fixed::snapshot_vfunc(snapshot);
  }

private:
  Glib::RefPtr<Gdk::Pixbuf> m_pixbuf;
};


class AZR3GUI : public Gtk::Box {
public:

  sigc::signal<void(uint32_t, float)> signal_set_control;
  sigc::signal<void(unsigned char)> signal_set_program;
  sigc::signal<void(unsigned char, std::string)> signal_save_program;

  AZR3GUI();

  void set_control(uint32_t port, float value);
  void add_program(unsigned char number, const char* name);
  void remove_program(unsigned char number);
  void set_program(unsigned char number);
  void clear_programs();

  static Glib::RefPtr<Gdk::Pixbuf> pixbuf_from_file(const std::string& file);

protected:

  void control_changed(uint32_t index, float new_value);
  void program_changed(int program);

  static std::string note2str(long note);

  void splitbox_clicked();
  Knob* add_knob(PixbufFixed& fbox, Glib::RefPtr<Gdk::Pixbuf>& pm, size_t port,
                 float min, float max, float value,
                 int xoffset, int yoffset,
                 float dmin, float dmax, bool decimal);
  Drawbar* add_drawbar(PixbufFixed& fbox, Glib::RefPtr<Gdk::Pixbuf>& pm,
                       size_t port, float min, float max, float value,
                       int xoffset, int yoffset,
                       Drawbar::Type type);
  Switch* add_switch(PixbufFixed& fbox, size_t port,
                     int xoffset, int yoffset, Switch::Type type);
  Gtk::Widget* add_clickbox(PixbufFixed& fbox, int xoffset, int yoffset,
                             int width, int height);
  Textbox* add_textbox(PixbufFixed& fbox, Glib::RefPtr<Gdk::Pixbuf>& pm,
                       int xoffset, int yoffset, int lines,
                       int width, int height);
  bool change_mode(bool fx_mode, PixbufFixed& fbox);
  void splitpoint_changed();
  void update_program_menu();
  void update_split_menu();
  void display_scroll(int line, double dy);
  void save_program();


  bool m_showing_fx_controls;
  std::vector<Gtk::Widget*> m_fx_widgets;
  std::vector<Gtk::Widget*> m_voice_widgets;
  std::map<int, std::string> m_programs;
  int m_current_program;
  int m_splitkey;
  Textbox* m_tbox;
  Switch* m_splitswitch;
  Glib::RefPtr<Gtk::Adjustment> m_splitpoint_adj;
  PixbufFixed m_fbox;
  PixbufFixed m_vbox;
  std::vector<Glib::RefPtr<Gtk::Adjustment>> m_adj;

  // Background pixbufs for the two panels
  Glib::RefPtr<Gdk::Pixbuf> m_panel_pixbuf;
  Glib::RefPtr<Gdk::Pixbuf> m_voice_pixbuf;
};


#endif

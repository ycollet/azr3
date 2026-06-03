/****************************************************************************

    AZR-3 - An organ synth

    Copyright (C) 2006-2010 Lars Luthman <lars.luthman@gmail.com>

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

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

#include "main.hpp"
#include "optionparser.hpp"

using namespace std;


static string user_presets_path() {
  string config_dir;
  if (const char* xdg = getenv("XDG_CONFIG_HOME"))
    config_dir = xdg;
  else if (const char* home = getenv("HOME"))
    config_dir = string(home) + "/.config";
  else
    return {};
  string app_dir = config_dir + "/azr3-jack";
  mkdir(app_dir.c_str(), 0755);
  return app_dir + "/presets";
}


Main::Main(int& argc, char**& argv) : m_ok(false) {

  // parse arguments
  OptionParser op;
  bool help(false);
  bool version(false);
  unsigned preset_no(128);
  string jack_name("AZR-3");
  try {
    op.set_env_prefix("AZR3_JACK_")
      .add_bare("help", "h", help,
                "Display this help text and exit.")
      .add_bare("version", "v", version,
                "Display version information and exit.")
      .add("preset", "p", "NUMBER", preset_no,
           "Load the preset with the given number instead of\n"
           "the first available one.")
      .add("jack-name", "j", "NAME", jack_name,
           "Set the name of the JACK client. The default is\n"
           "'AZR-3'. Note that JACK may change this name by\n"
           "e.g. adding a number at the end if needed.")
      .parse_env()
      .parse(argc, argv);
  }
  catch (runtime_error& e) {
    cerr << e.what() << endl;
    return;
  }

  if (help || version) {
    cout << argv[0] << " version " << PACKAGE_VERSION << '\n'
         << "This JACK version ported by Lars Luthman <lars.luthman@gmail.com>\n"
         << "from the VST original by Rumpelrausch Täips\n\n";
    if (help) {
      cout << "Program options:\n\n";
      op.print_help(cout);
      op.print_env_help(cout);
    }
    cout << flush;
    return;
  }

  // initialise controls with default values
  float defaults[] = { 0.00, 0.20, 0.20, 0.00, 0.00, 0.75, 0.50, 0.60, 0.60,
                       0.00, 0.22, 0.00, 1.00, 1.00, 0.00, 0.00, 0.00, 0.00,
                       0.00, 0.00, 0.00, 0.00, 0.30, 0.35, 0.00, 0.00, 0.00,
                       0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00,
                       0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.40,
                       0.00, 0.66, 0.00, 1.00, 0.00, 0.10, 0.65, 0.05, 0.78,
                       0.50, 0.50, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00 };
  memcpy(m_controls, defaults, 63 * sizeof(float));
  memcpy(m_gui_controls, defaults, 63 * sizeof(float));
  for (int i = 0; i < 128; ++i)
    memcpy(m_presets[i].values, defaults, 63 * sizeof(float));
  pthread_mutex_init(&m_engine_wlock, 0);
  pthread_mutex_init(&m_gui_wlock, 0);
  // Semaphore members are default-constructed to 0 in main.hpp

  // load presets
  load_presets(DATADIR "/presets");
  {
    string user_path = user_presets_path();
    if (!user_path.empty()) {
      // one-time migration: copy $HOME/.azr3_jack_presets if the XDG file doesn't exist yet
      if (const char* home = getenv("HOME")) {
        string old_path = string(home) + "/.azr3_jack_presets";
        struct stat old_st, new_st;
        if (stat(old_path.c_str(), &old_st) == 0 && stat(user_path.c_str(), &new_st) != 0) {
          ifstream src(old_path, ios::binary);
          ofstream dst(user_path, ios::binary);
          dst << src.rdbuf();
        }
      }
      load_presets(user_path.c_str());
    }
  }

  // initialise JACK client
  m_jack_client = jack_client_open(jack_name.c_str(), jack_options_t(0), 0);
  m_midi_port = jack_port_register(m_jack_client, "MIDI",
                                   JACK_DEFAULT_MIDI_TYPE,
                                   JackPortIsInput, 0);
  m_left_port = jack_port_register(m_jack_client, "Left",
                                   JACK_DEFAULT_AUDIO_TYPE,
                                   JackPortIsOutput, 0);
  m_right_port = jack_port_register(m_jack_client, "Right",
                                    JACK_DEFAULT_AUDIO_TYPE,
                                    JackPortIsOutput, 0);
  if (!(m_jack_client && m_midi_port && m_left_port && m_right_port)) {
    cerr << "Could not initialise JACK client!" << endl;
    return;
  }
  jack_set_process_callback(m_jack_client, &Main::static_process, this);

  // create the engine and connect the controls
  m_engine = new AZR3(jack_get_sample_rate(m_jack_client));
  for (uint32_t i = 0; i < 63; ++i)
    m_engine->connect_port(i, &m_controls[i]);

  // create GUI objects, initialise knobs and drawbars, connect signals
  m_app = Gtk::Application::create("org.azr3jack.azr3");
  m_win = new Gtk::Window;
  m_gui = new AZR3GUI;
  for (int i = 0; i < 128; ++i) {
    if (!m_presets[i].empty)
      m_gui->add_program(i, m_presets[i].name.c_str());
  }
  m_gui->signal_set_control.
    connect(sigc::mem_fun(*this, &Main::gui_changed_control));
  m_gui->signal_set_program.
    connect(sigc::mem_fun(*this, &Main::gui_set_preset));
  m_gui->signal_save_program.
    connect(sigc::mem_fun(*this, &Main::gui_save_preset));
  for (uint32_t i = 0; i < 63; ++i)
    m_gui->set_control(i, m_gui_controls[i]);

  // try to load the desired preset, if it doesn't work use the first one
  if (preset_no < 128 && !m_presets[preset_no].empty)
    gui_set_preset(preset_no);
  else {
    for (int i = 0; i < 128; ++i) {
      if (!m_presets[i].empty) {
        gui_set_preset(i);
        break;
      }
    }
  }

  m_win->set_title("AZR-3");
  m_win->set_resizable(false);
  m_win->set_child(*m_gui);

  m_ok = true;

  // NSM session management: announce if running under a session manager
  const char* nsm_url = getenv("NSM_URL");
  if (nsm_url) {
    m_nsm_server = lo_server_new(nullptr, nullptr);
    m_nsm_addr   = lo_address_new_from_url(nsm_url);
    if (m_nsm_server && m_nsm_addr) {
      lo_server_add_method(m_nsm_server, "/reply",            nullptr, lo_reply_handler, this);
      lo_server_add_method(m_nsm_server, "/nsm/client/open", "sss",   lo_open_handler,  this);
      lo_server_add_method(m_nsm_server, "/nsm/client/save", "",      lo_save_handler,  this);
      nsm_announce(argv[0]);
    }
  }
}


int Main::run(int argc, char** argv) {
  m_engine->activate();
  jack_activate(m_jack_client);

  Glib::signal_timeout().
    connect(sigc::bind_return(sigc::mem_fun(*this, &Main::check_changes),
                              true), 10);
  m_app->signal_activate().connect([this]() {
    m_app->add_window(*m_win);
    m_win->present();
  });

  int ret = m_app->run(argc, argv);
  jack_deactivate(m_jack_client);
  m_engine->deactivate();
  return ret;
}


bool Main::is_ok() const {
  return m_ok;
}


void Main::load_presets(char const* file) {
  ifstream fin(file);
  fin >> ws;
  while (fin.good()) {
    int number;
    fin >> number;
    if (number < 0 || number > 127) {
      cerr << "Invalid program number: " << number << endl
           << "Skipping the rest of " << file << endl;
      break;
    }
    for (int i = 0; i < 63; ++i) {
      float value;
      fin >> value;
      m_presets[number].values[i] = value;
      fin >> ws;
    }
    getline(fin, m_presets[number].name);
    fin >> ws;
    m_presets[number].empty = false;
    cout << "Loaded program " << number << ": " << m_presets[number].name << endl;
  }
}


void Main::write_presets(char const* file) {
  ofstream fout(file);
  for (unsigned char i = 0; i < 128; ++i) {
    if (!m_presets[i].empty) {
      fout << int(i);
      for (uint32_t p = 0; p < 63; ++p)
        fout << " " << m_presets[i].values[p];
      fout << " " << m_presets[i].name << endl;
    }
  }
}


void Main::gui_changed_control(uint32_t index, float value) {
  pthread_mutex_lock(&m_gui_wlock);
  m_gui_controls[index] = value;
  pthread_mutex_unlock(&m_gui_wlock);
  m_gui_changed.post();
}


void Main::gui_set_preset(unsigned char number) {
  if (number < 128) {
    pthread_mutex_lock(&m_gui_wlock);
    for (int i = 0; i < 63; ++i)
      m_gui_controls[i] = m_presets[number].values[i];
    m_program = number;
    pthread_mutex_unlock(&m_gui_wlock);
    m_gui_changed.post();
    for (int i = 0; i < 63; ++i)
      m_gui->set_control(i, m_presets[number].values[i]);
    m_gui->set_program(number);
  }
}


void Main::gui_save_preset(unsigned char number, const string& name) {
  if (number < 128) {
    m_presets[number].empty = false;
    memcpy(&m_presets[number].values[0], m_gui_controls, sizeof(float) * 63);
    m_presets[number].name = name;
    m_gui->add_program(number, name.c_str());
    m_gui->set_program(number);
    m_program = number;
    string user_path = user_presets_path();
    if (!user_path.empty())
      write_presets(user_path.c_str());
  }
}


bool Main::engine_changed_control(uint32_t index, float value) {
  if (pthread_mutex_trylock(&m_engine_wlock))
    return false;
  m_controls[index] = value;
  pthread_mutex_unlock(&m_engine_wlock);
  m_engine_changed.post();
  return true;
}


void Main::check_changes() {
  if (m_nsm_server)
    nsm_poll();

  static float tmp[63];
  if (m_engine_changed.try_wait()) {
    while (m_engine_changed.try_wait());
    pthread_mutex_lock(&m_engine_wlock);
    memcpy(tmp, m_controls, sizeof(float) * 63);
    pthread_mutex_unlock(&m_engine_wlock);
    for (uint32_t i = 0; i < 63; ++i) {
      if (tmp[i] != m_gui_controls[i]) {
        m_gui_controls[i] = tmp[i];
        m_gui->set_control(i, tmp[i]);
      }
    }
  }
  if (m_program_changed.try_wait()) {
    while (m_program_changed.try_wait());
    gui_set_preset(m_program);
  }
}


int Main::process(jack_nframes_t nframes) {

  // get control changes from the GUI thread
  if (m_gui_changed.value() > 0) {
    if (!pthread_mutex_trylock(&m_gui_wlock)) {
      while (m_gui_changed.try_wait());
      memcpy(m_controls, m_gui_controls, 63 * sizeof(float));
      pthread_mutex_unlock(&m_gui_wlock);
    }
  }

  m_engine->connect_port(63, jack_port_get_buffer(m_midi_port, nframes));
  m_engine->connect_port(64, jack_port_get_buffer(m_left_port, nframes));
  m_engine->connect_port(65, jack_port_get_buffer(m_right_port, nframes));

  // XXX It isn't really safe to write automated changes here since the GUI
  //     may be reading from the control values - the mutex isn't locked
  m_engine->run(nframes);

  if (m_engine->controls_has_changed())
    m_engine_changed.post();
  unsigned char prog = m_engine->received_program_change();
  if (prog != 255) {
    m_program = prog;
    m_program_changed.post();
  }

  return 0;
}


int Main::static_process(jack_nframes_t frames, void* arg) {
  return static_cast<Main*>(arg)->process(frames);
}


Main::~Main() {
  if (m_nsm_server) lo_server_free(m_nsm_server);
  if (m_nsm_addr)   lo_address_free(m_nsm_addr);
}


void Main::nsm_announce(const char* exe) {
  lo_send_from(m_nsm_addr, m_nsm_server, LO_TT_IMMEDIATE,
               "/nsm/server/announce", "sssiii",
               "AZR-3", "", exe, 1, 2, (int)getpid());
}


int Main::lo_reply_handler(const char* /*path*/, const char* /*types*/,
                            lo_arg** argv, int argc,
                            lo_message /*msg*/, void* data) {
  Main* m = static_cast<Main*>(data);
  if (argc > 0 && strcmp(&argv[0]->s, "/nsm/server/announce") == 0)
    m->m_nsm_active = true;
  return 0;
}


int Main::lo_open_handler(const char* /*path*/, const char* /*types*/,
                           lo_arg** argv, int /*argc*/,
                           lo_message /*msg*/, void* data) {
  Main* m = static_cast<Main*>(data);
  m->m_nsm_pending_path = &argv[0]->s;
  m->m_nsm_open_pending = true;
  return 0;
}


int Main::lo_save_handler(const char* /*path*/, const char* /*types*/,
                           lo_arg** /*argv*/, int /*argc*/,
                           lo_message /*msg*/, void* data) {
  static_cast<Main*>(data)->m_nsm_save_pending = true;
  return 0;
}


void Main::nsm_open(const std::string& path) {
  if (path.find("..") != std::string::npos) {
    lo_send_from(m_nsm_addr, m_nsm_server, LO_TT_IMMEDIATE,
                 "/error", "sis", "/nsm/client/open", -1, "invalid path");
    return;
  }
  m_nsm_path = path;
  mkdir(path.c_str(), 0755);

  for (int i = 0; i < 128; ++i)
    m_presets[i] = Preset();
  load_presets((path + "/presets").c_str());

  m_gui->clear_programs();
  for (int i = 0; i < 128; ++i) {
    if (!m_presets[i].empty)
      m_gui->add_program(i, m_presets[i].name.c_str());
  }
  for (int i = 0; i < 128; ++i) {
    if (!m_presets[i].empty) {
      gui_set_preset(i);
      break;
    }
  }

  lo_send_from(m_nsm_addr, m_nsm_server, LO_TT_IMMEDIATE,
               "/reply", "ss", "/nsm/client/open", "session opened");
}


void Main::nsm_save() {
  if (!m_nsm_path.empty())
    write_presets((m_nsm_path + "/presets").c_str());
  lo_send_from(m_nsm_addr, m_nsm_server, LO_TT_IMMEDIATE,
               "/reply", "ss", "/nsm/client/save", "state saved");
}


void Main::nsm_poll() {
  lo_server_recv_noblock(m_nsm_server, 0);
  if (m_nsm_open_pending) {
    m_nsm_open_pending = false;
    nsm_open(m_nsm_pending_path);
  }
  if (m_nsm_save_pending) {
    m_nsm_save_pending = false;
    nsm_save();
  }
}


int main(int argc, char** argv) {
  Main m(argc, argv);
  if (m.is_ok())
    return m.run(argc, argv);
  return 1;
}

/****************************************************************************

    azr3_lv2.cpp - LV2 plugin wrapper for AZR-3

    Copyright (C) 2006-2007 Lars Luthman <lars.luthman@gmail.com>

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.

****************************************************************************/

#include <cstdlib>
#include <cstring>

#include <lv2/core/lv2.h>
#include <lv2/atom/atom.h>
#include <lv2/atom/util.h>
#include <lv2/midi/midi.h>
#include <lv2/urid/urid.h>

#include "azr3.hpp"
#include "jack_midi_shim.hpp"

#define AZR3_URI "http://ll-plugins.nongnu.org/lv2/azr3"

// Port indices matching azr3.ttl declarations
enum {
  PORT_CTRL_FIRST = 0,
  PORT_CTRL_LAST  = 62,   // kNumParams - 1
  PORT_MIDI_IN    = 63,
  PORT_LEFT       = 64,
  PORT_RIGHT      = 65,
  PORT_COUNT      = 66
};

struct AZR3Plugin {
  AZR3*                     engine;
  LV2MidiBuffer             midi_buf;
  LV2_URID                  urid_midi_event;
  LV2_URID                  urid_atom_sequence;

  // Cached port pointers
  float*                    controls[63];
  const LV2_Atom_Sequence*  midi_in;
  float*                    left;
  float*                    right;
};


static LV2_Handle instantiate(const LV2_Descriptor*     /*descriptor*/,
                               double                    rate,
                               const char*               /*bundle_path*/,
                               const LV2_Feature* const* features) {
  // Locate the URID map feature
  LV2_URID_Map* map = nullptr;
  for (int i = 0; features[i]; ++i) {
    if (!strcmp(features[i]->URI, LV2_URID__map))
      map = static_cast<LV2_URID_Map*>(features[i]->data);
  }
  if (!map)
    return nullptr;

  AZR3Plugin* self = new AZR3Plugin;
  memset(self->controls, 0, sizeof(self->controls));
  self->midi_in             = nullptr;
  self->left                = nullptr;
  self->right               = nullptr;
  self->midi_buf.count      = 0;
  self->urid_midi_event     = map->map(map->handle, LV2_MIDI__MidiEvent);
  self->urid_atom_sequence  = map->map(map->handle, LV2_ATOM__Sequence);
  self->engine              = new AZR3(rate);
  return self;
}


static void connect_port(LV2_Handle instance, uint32_t port, void* data) {
  AZR3Plugin* self = static_cast<AZR3Plugin*>(instance);
  if (port <= PORT_CTRL_LAST) {
    self->controls[port] = static_cast<float*>(data);
    // Forward immediately so run() doesn't need to loop over all 63 ports.
    // Audio/MIDI ports are re-connected each run() because their buffer
    // addresses can change every cycle; control port pointers do not.
    self->engine->connect_port(port, static_cast<float*>(data));
  } else if (port == PORT_MIDI_IN)
    self->midi_in = static_cast<const LV2_Atom_Sequence*>(data);
  else if (port == PORT_LEFT)
    self->left = static_cast<float*>(data);
  else if (port == PORT_RIGHT)
    self->right = static_cast<float*>(data);
}


static void activate(LV2_Handle instance) {
  static_cast<AZR3Plugin*>(instance)->engine->activate();
}


static void run(LV2_Handle instance, uint32_t n_samples) {
  AZR3Plugin* self = static_cast<AZR3Plugin*>(instance);
  AZR3*       eng  = self->engine;

  // Audio output ports are required — bail if the host hasn't connected them yet
  if (!self->left || !self->right)
    return;

  // Convert LV2 atom MIDI events into LV2MidiBuffer
  LV2MidiBuffer& mb = self->midi_buf;
  mb.count = 0;
  if (self->midi_in) {
    LV2_ATOM_SEQUENCE_FOREACH(self->midi_in, ev) {
      if (ev->body.type == self->urid_midi_event &&
          ev->body.size <= 4 &&
          mb.count < LV2MidiBuffer::MAX_EVENTS) {
        LV2MidiBuffer::Event& e = mb.events[mb.count++];
        e.time = (jack_nframes_t)ev->time.frames;
        e.size = ev->body.size;
        memcpy(e.data, LV2_ATOM_BODY_CONST(&ev->body), ev->body.size);
      }
    }
  }

  eng->connect_port(PORT_MIDI_IN, &mb);
  eng->connect_port(PORT_LEFT,  self->left);
  eng->connect_port(PORT_RIGHT, self->right);

  eng->run(n_samples);
}


static void deactivate(LV2_Handle instance) {
  static_cast<AZR3Plugin*>(instance)->engine->deactivate();
}


static void cleanup(LV2_Handle instance) {
  AZR3Plugin* self = static_cast<AZR3Plugin*>(instance);
  delete self->engine;
  delete self;
}


static const void* extension_data(const char* /*uri*/) {
  return nullptr;
}


static const LV2_Descriptor descriptor = {
  AZR3_URI,
  instantiate,
  connect_port,
  activate,
  run,
  deactivate,
  cleanup,
  extension_data
};


LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t index) {
  return index == 0 ? &descriptor : nullptr;
}

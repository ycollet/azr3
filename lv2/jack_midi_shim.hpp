/****************************************************************************

    jack_midi_shim.hpp - Fake JACK MIDI API for LV2 build

    This header is force-included before azr3.cpp so that the real
    <jack/midiport.h> is skipped (its include-guard __JACK_MIDIPORT_H is
    already defined here).  The LV2 wrapper fills an LV2MidiBuffer struct
    and points engine port 63 at it; the inline functions below implement the
    JACK MIDI API on top of that buffer.

****************************************************************************/

#ifndef __JACK_MIDIPORT_H
#define __JACK_MIDIPORT_H

#include <stdint.h>
#include <stddef.h>

typedef uint32_t jack_nframes_t;
typedef unsigned char jack_midi_data_t;

typedef struct {
  jack_nframes_t   time;
  size_t           size;
  jack_midi_data_t* buffer;
} jack_midi_event_t;


/** Simple MIDI event buffer filled by the LV2 wrapper. */
struct LV2MidiBuffer {
  static const int MAX_EVENTS = 256;
  struct Event {
    jack_nframes_t   time;
    jack_midi_data_t data[4];
    size_t           size;
  } events[MAX_EVENTS];
  int count;
};


inline jack_nframes_t jack_midi_get_event_count(void* buf,
                                                 jack_nframes_t /*nframes*/) {
  return static_cast<LV2MidiBuffer*>(buf)->count;
}

inline int jack_midi_event_get(jack_midi_event_t* ev, void* buf,
                                uint32_t idx, jack_nframes_t /*nframes*/) {
  LV2MidiBuffer* mb = static_cast<LV2MidiBuffer*>(buf);
  if (idx >= (uint32_t)mb->count)
    return -1;
  ev->time   = mb->events[idx].time;
  ev->size   = mb->events[idx].size;
  ev->buffer = mb->events[idx].data;
  return 0;
}

#endif /* __JACK_MIDIPORT_H */

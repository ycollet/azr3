/****************************************************************************
    AZR-3 LV2 UI — Gtk4UI wrapper around AZR3GUI
****************************************************************************/

#include <cstring>

#include <lv2/ui/ui.h>
#include <gtkmm.h>

#include "azr3gui.hpp"

#define AZR3_URI    "http://ll-plugins.nongnu.org/lv2/azr3"
#define AZR3_UI_URI "http://ll-plugins.nongnu.org/lv2/azr3#ui"

struct AZR3UI {
    AZR3GUI*             gui;
    LV2UI_Write_Function write_fn;
    LV2UI_Controller     controller;
};

static LV2UI_Handle ui_instantiate(
    const LV2UI_Descriptor*   /*descriptor*/,
    const char*               /*plugin_uri*/,
    const char*               /*bundle_path*/,
    LV2UI_Write_Function      write_function,
    LV2UI_Controller          controller,
    LV2UI_Widget*             widget,
    const LV2_Feature* const* /*features*/)
{
    if (!gtk_is_initialized())
        gtk_init();

    AZR3UI* self    = new AZR3UI;
    self->write_fn   = write_function;
    self->controller = controller;
    self->gui        = new AZR3GUI;

    self->gui->signal_set_control.connect(
        [self](uint32_t port, float value) {
            self->write_fn(self->controller, port, sizeof(float), 0, &value);
        });

    *widget = static_cast<LV2UI_Widget>(self->gui->gobj());
    return static_cast<LV2UI_Handle>(self);
}

static void ui_cleanup(LV2UI_Handle handle)
{
    AZR3UI* self = static_cast<AZR3UI*>(handle);
    delete self->gui;
    delete self;
}

static void ui_port_event(LV2UI_Handle handle, uint32_t port_index,
                           uint32_t /*buffer_size*/, uint32_t /*format*/,
                           const void* buffer)
{
    AZR3UI* self = static_cast<AZR3UI*>(handle);
    if (port_index < 63)
        self->gui->set_control(port_index, *static_cast<const float*>(buffer));
}

static int ui_idle(LV2UI_Handle /*handle*/) {
    while (g_main_context_iteration(nullptr, FALSE)) {}
    return 0;
}

static const LV2UI_Idle_Interface ui_idle_iface = { ui_idle };

static const void* ui_extension_data(const char* uri) {
    if (!strcmp(uri, LV2_UI__idleInterface))
        return &ui_idle_iface;
    return nullptr;
}

static const LV2UI_Descriptor ui_descriptor = {
    AZR3_UI_URI,
    ui_instantiate,
    ui_cleanup,
    ui_port_event,
    ui_extension_data
};

LV2_SYMBOL_EXPORT const LV2UI_Descriptor* lv2ui_descriptor(uint32_t index)
{
    return index == 0 ? &ui_descriptor : nullptr;
}

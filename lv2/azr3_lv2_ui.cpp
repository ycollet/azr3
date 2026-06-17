/****************************************************************************
    AZR-3 LV2 UI — Gtk4UI (embedded) + ExternalUI (standalone window)
****************************************************************************/

#include <cstring>

#include <lv2/ui/ui.h>
#include <gtkmm.h>

#include "azr3gui.hpp"

#define AZR3_URI        "http://ll-plugins.nongnu.org/lv2/azr3"
#define AZR3_UI_URI     AZR3_URI "#ui"
#define AZR3_UI_EXT_URI AZR3_URI "#ui_ext"

// gtk_init() alone initialises the GTK C library but does NOT register the
// gtkmm C++ type-wrapper table (wrap_func_table) used by Glib::wrap().
// Without that table every Glib::wrap<GdkPixbuf>() call fails with
// "wrap_func_table != nullptr" and images never load.
//
// Gtk::init() (the C++ free function) was not yet in the public API of the
// gtkmm version shipped with Fedora 44.  Instead we create a
// Gtk::Application — without ever calling run() — which triggers the full
// gtkmm/gdkmm/pangomm C++ type registration as a side-effect of
// constructing the application object.
static void ensure_gtkmm_init() {
    static bool done = false;
    if (!done) {
        done = true;
        if (!gtk_is_initialized())
            gtk_init();
        // Stored statically so it stays alive for the process lifetime.
        // NON_UNIQUE prevents D-Bus primary-instance registration.
        static auto s_app = Gtk::Application::create(
            "org.azr3.lv2ui",
            static_cast<Gio::Application::Flags>(G_APPLICATION_NON_UNIQUE));
    }
}

// ─── Gtk4UI (embedded widget, for hosts with native Gtk4 support) ───────────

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
    ensure_gtkmm_init();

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

// ─── ExternalUI (standalone Gtk4 window, KX-studio extension) ───────────────
// Supported by Carla and QTractor without any bridge binary.
//
// The LV2_External_UI_Widget struct must be the first member of AZR3ExtUI so
// that the host can cast between the two pointer types safely.

#define LV2_EXTERNAL_UI_URI "http://kxstudio.sf.net/ns/lv2ext/external-ui"

struct LV2ExternalUIWidget {
    void (*run )(LV2ExternalUIWidget*);
    void (*show)(LV2ExternalUIWidget*);
    void (*hide)(LV2ExternalUIWidget*);
};

struct AZR3ExtUI {
    LV2ExternalUIWidget  widget;   // MUST be first member
    Gtk::Window*         window;
    AZR3GUI*             gui;
    LV2UI_Write_Function write_fn;
    LV2UI_Controller     controller;
};

static void ext_run(LV2ExternalUIWidget* /*w*/) {
    // Qt hosts (Carla, QTractor) already run the GLib main loop via
    // QEventDispatcherGlib.  Calling g_main_context_iteration from within
    // a GLib dispatch callback causes recursive GTK rendering and a Pango
    // segfault.  GTK events are processed by the host's event loop — noop.
}

static void ext_show(LV2ExternalUIWidget* w) {
    reinterpret_cast<AZR3ExtUI*>(w)->window->present();
}

static void ext_hide(LV2ExternalUIWidget* w) {
    reinterpret_cast<AZR3ExtUI*>(w)->window->hide();
}

static LV2UI_Handle ext_instantiate(
    const LV2UI_Descriptor*   /*descriptor*/,
    const char*               /*plugin_uri*/,
    const char*               /*bundle_path*/,
    LV2UI_Write_Function      write_fn,
    LV2UI_Controller          controller,
    LV2UI_Widget*             widget,
    const LV2_Feature* const* /*features*/)
{
    ensure_gtkmm_init();

    AZR3ExtUI* self   = new AZR3ExtUI;
    self->widget.run  = ext_run;
    self->widget.show = ext_show;
    self->widget.hide = ext_hide;
    self->write_fn    = write_fn;
    self->controller  = controller;
    self->gui         = new AZR3GUI;
    self->window      = new Gtk::Window;

    self->window->set_title("AZR-3");
    self->window->set_resizable(false);
    self->window->set_child(*self->gui);

    // Intercept the close button: hide instead of destroy so the host can
    // re-show the window without re-instantiating the UI.
    self->window->signal_close_request().connect([self]() -> bool {
        self->window->hide();
        return true;
    }, false);

    self->gui->signal_set_control.connect(
        [self](uint32_t port, float value) {
            self->write_fn(self->controller, port, sizeof(float), 0, &value);
        });

    *widget = static_cast<LV2UI_Widget>(self);
    return static_cast<LV2UI_Handle>(self);
}

static void ext_cleanup(LV2UI_Handle handle)
{
    AZR3ExtUI* self = static_cast<AZR3ExtUI*>(handle);
    self->window->hide();
    delete self->window;   // GTK unrefs and destroys the child gui widget too
    delete self;
}

static void ext_port_event(LV2UI_Handle handle, uint32_t port_index,
                            uint32_t /*buffer_size*/, uint32_t /*format*/,
                            const void* buffer)
{
    AZR3ExtUI* self = static_cast<AZR3ExtUI*>(handle);
    if (port_index < 63)
        self->gui->set_control(port_index, *static_cast<const float*>(buffer));
}

static int ext_idle(LV2UI_Handle /*handle*/) {
    return 0;  // host's GLib loop drives GTK; nothing to do here
}

static const LV2UI_Idle_Interface ext_idle_iface = { ext_idle };

static const void* ext_extension_data(const char* uri) {
    if (!strcmp(uri, LV2_UI__idleInterface))
        return &ext_idle_iface;
    return nullptr;
}

static const LV2UI_Descriptor ext_descriptor = {
    AZR3_UI_EXT_URI,
    ext_instantiate,
    ext_cleanup,
    ext_port_event,
    ext_extension_data
};

// ─── Descriptor table ────────────────────────────────────────────────────────

LV2_SYMBOL_EXPORT const LV2UI_Descriptor* lv2ui_descriptor(uint32_t index)
{
    if (index == 0) return &ui_descriptor;
    if (index == 1) return &ext_descriptor;
    return nullptr;
}

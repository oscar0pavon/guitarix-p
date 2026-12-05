/*
 * Copyright (C) 2009, 2010 Hermann Meyer, James Warden, Andreas Degert
 * Copyright (C) 2011 Pete Shorthose
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 * ---------------------------------------------------------------------------
 * ----------------------------------------------------------------------------
 *
 *    This is gx_head main.
 *
 * ----------------------------------------------------------------------------
 */

#include "guitarix.h"       // NOLINT
#include "gx_amp_design.h"
#include "gx_pengine_window.h"
#include "jsonrpc.h"

#include <thread>

using std::cerr;
using std::cout;
using std::endl;

/****************************************************************
 ** class PosixSignals
 **
 ** Block unix signals and catch them in a special thread.
 ** Blocking is inherited by all threads created after an
 ** instance of PosixSignals
 */

class PosixSignals {
private:
    sigset_t waitset;
    std::thread thread;
    volatile bool exit;
    void signal_helper_thread();
    void quit_slot();
    void gx_ladi_handler();

public:
    PosixSignals();
    ~PosixSignals();
};

PosixSignals::PosixSignals()
    : waitset(),
      thread(),
      exit(false) {
    GxExit::get_instance().set_ui_thread();
    sigemptyset(&waitset);
    for (int sig : {SIGUSR1, SIGINT, SIGQUIT, SIGTERM, SIGHUP}) {
        sigaddset(&waitset, sig);
    }
    sigprocmask(SIG_BLOCK, &waitset, NULL);
    thread = std::thread(&PosixSignals::signal_helper_thread, this);
}

PosixSignals::~PosixSignals() {
    exit = true;
    pthread_kill(thread.native_handle(), SIGINT);
    thread.join();
    sigprocmask(SIG_UNBLOCK, &waitset, NULL);
}

void PosixSignals::quit_slot() {
    GxExit::get_instance().exit_program();
}

void PosixSignals::gx_ladi_handler() {
    gx_print_warning(
        _("signal_handler"), _("signal USR1 received, save settings"));
    if (gx_preset::GxSettings::instance) {
        bool cur_state = gx_preset::GxSettings::instance->get_auto_save_state();
        gx_preset::GxSettings::instance->disable_autosave(false);
        gx_preset::GxSettings::instance->auto_save_state();
        gx_preset::GxSettings::instance->disable_autosave(cur_state);
    }
}

// wait for signals and handle them on the main loop
void PosixSignals::signal_helper_thread() {
    pthread_sigmask(SIG_BLOCK, &waitset, NULL);
    bool seen = false;
    while (true) {
        int sig;
        const int ret = sigwait(&waitset, &sig);
        if (exit) {
            break;
        }
        if (ret != 0) {
            continue;
        }
        if (sig == SIGUSR1) {
            Glib::signal_idle().connect_once(
                sigc::mem_fun(*this, &PosixSignals::gx_ladi_handler));
        } else if (!seen) {
            printf("\nquit (%s)\n", strsignal(sig));
            Glib::signal_idle().connect_once(sigc::mem_fun(*this, &PosixSignals::quit_slot));
            seen = true;
        } else {
            GxExit::get_instance().exit_program("\nQUIT\n");
        }
    }
}

static void exception_handler() {
    try {
        throw; // re-throw current exception
    } catch (const GxFatalError& error) {
        cerr << error.what() << endl;
        gx_print_fatal(_("Guitarix fatal error"), error.what());
    } catch (const Glib::OptionError &error) {
        cerr << error.what() << endl;
        cerr << _("use \"guitarix -h\" to get a help text") << endl;
        gx_print_fatal(_("Guitarix Commandline Option Error"),
                Glib::ustring::compose(
                "%1\n%2",
                error.what(),
                _("use \"guitarix -h\" to get a help text")));
    } catch (const Glib::Error& error) {
        const GError *perr = error.gobj();
        Glib::ustring msg = Glib::ustring::compose(
            "Glib::Error[%1/%2]: %3",
            g_quark_to_string(perr->domain),
            perr->code,
            (perr->message) ? perr->message : "(null)");
        cerr << msg << endl;
        gx_print_fatal(_("Guitarix fatal error"), msg);
    } catch (const std::exception& except) {
        Glib::ustring msg = Glib::ustring::compose(
            "std::exception: %1", except.what());
        cerr << msg << endl;
        gx_print_fatal(_("Guitarix fatal error"), msg);
    } catch(...) {
        cerr << _("unknown error") << endl;
        gx_print_fatal(_("Guitarix fatal error"),_("unknown error"));
    }
}

static void mainHeadless(int argc, char *argv[]) {
    Glib::init();
    Gio::init();

    PosixSignals posixsig;
    gx_system::CmdlineOptions options;
    options.parse(argc, argv);
    options.process(argc, argv);
    // ---------------- Check for working user directory  -------------
    bool need_new_preset;
    gx_preset::GxSettings::check_settings_dir(options, &need_new_preset);

    gx_engine::GxMachine machine(options);

    gx_jack::GxJack::rt_watchdog_set_limit(options.get_idle_thread_timeout());
    machine.loadstate();
    //if (!in_session) {
    //    gx_settings.disable_autosave(options.get_opt_auto_save());
    //}

    if (! machine.get_jack()->gx_jack_connection(true, true, 0, options)) {
        cerr << "can't connect to jack\n";
        return;
    }
    if (need_new_preset) {
        machine.create_default_scratch_preset();
    }
    // when midiout is requested we need to reload state in order to send midi feedback
    if (options.system_midiout) machine.loadstate();
    if (options.system_tuner_midiout) machine.set_parameter_value("system.midiout_tuner", true);
    if (!options.get_setbank().empty())
        machine.load_preset(machine.get_bank_file(options.get_cmdline_bank()), options.get_cmdline_preset()); 
    // ----------------------- Run Glib main loop ----------------------
    cout << "      ---------------------------------------------" << endl <<
            "      *     ____       _ _             _          *" << endl <<
            "      *    / ___|_   _(_) |_ __ _ _ __(_)_  __    *" << endl <<
            "      *   | |  _| | | | | __/ _` | '__| \\ \\/ /    *" << endl <<
            "      *   | |_| | |_| | | || (_| | |  | |>  <     *" << endl <<
            "      *    \\____|\\__,_|_|\\__\\__,_|_|  |_/_/\\_\\    *" << endl <<
            "      *                                           *" << endl <<
            "      ---------------------------------------------" << endl <<
            "             Press Ctrl-C to quit                  " << endl;
    Glib::RefPtr<Glib::MainLoop> loop = Glib::MainLoop::create();
    machine.get_jack()->shutdown.connect(sigc::mem_fun(loop.operator->(),&Glib::MainLoop::quit));
    int port = options.get_rpcport();
    if (port == RPCPORT_DEFAULT) {
        port = 7000;
    }
    if (port != RPCPORT_NONE) {
        machine.start_socket(sigc::mem_fun(loop.operator->(),&Glib::MainLoop::quit), options.get_rpcaddress(), port);
        loop->run();
    } else {
        loop->run();
    }
}

static void print_message(const Glib::ustring& message, GxLogger::MsgType type, bool plugged) {
    if (type != GxLogger::kInfo) {
        std::cerr << message << std::endl;
    }
}

static void mainAmp(int argc, char *argv[]) {
    setlocale(LC_ALL, "");
    Glib::init();
    Gio::init();

    PosixSignals posixsig;
    Glib::add_exception_handler(sigc::ptr_fun(exception_handler));
    gx_system::CmdlineOptions options;
    options.parse(argc, argv);
    options.process(argc, argv);
    if (!options.get_log_terminal()) {
        GxLogger::get_logger().signal_message().connect(sigc::ptr_fun(print_message));
    }
    if (!gx_window_available()) {
        gx_print_fatal("window", "the amp window needs a Wayland session");
    }

    bool need_new_preset;
    gx_preset::GxSettings::check_settings_dir(options, &need_new_preset);
    gx_engine::GxMachine machine(options);
    gx_jack::GxJack::rt_watchdog_set_limit(options.get_idle_thread_timeout());
    Glib::RefPtr<Glib::MainLoop> loop = Glib::MainLoop::create();
    const sigc::slot<void> quit = sigc::mem_fun(loop.operator->(), &Glib::MainLoop::quit);

    machine.loadstate();
    machine.disable_autosave(options.get_opt_save_on_exit());
    gx_jack::GxJack& jack = *machine.get_jack();
    if (!jack.gx_jack_connection(true, true, 0, options)) {
        gx_print_fatal("jack", "cannot connect to the server");
    }
    jack.shutdown.connect(quit);
    machine.set_jack_insert(machine.get_parameter_value<bool>("engine.insert"));
    if (need_new_preset) {
        machine.create_default_scratch_preset();
    }
    // midi feedback needs the state loaded again
    if (options.system_midiout) machine.loadstate();
    if (options.system_tuner_midiout) machine.set_parameter_value("system.midiout_tuner", true);
    if (!options.get_setbank().empty()) {
        machine.load_preset(machine.get_bank_file(options.get_cmdline_bank()), options.get_cmdline_preset());
    }
    const int port = options.get_rpcport();
    if (port != RPCPORT_DEFAULT && port != RPCPORT_NONE) {
        machine.start_socket(quit, options.get_rpcaddress(), port);
    }

    gx_studio::AmpFollower follower(machine);
    PengineWindow window(machine);
    window.signal_closed().connect(quit);
    window.signal_failed().connect(sigc::bind(
        sigc::ptr_fun(static_cast<void (*)(const char*, const std::string&)>(gx_print_fatal)),
        "window", std::string("the amp window cannot load its models")));
    loop->run();
    machine.stop_socket();
}

static bool is_headless(int argc, char *argv[]) {
    for (int i = 0; i < argc; ++i) {
        if (strcmp(argv[i], "-N") == 0 || strcmp(argv[i], "--nogui") == 0) {
            return true;
        }
    }
    return false;
}

int main(int argc, char *argv[]) {
    // This is a hack. If we start qjackctl, we want to make sure it scale
    // automatically for HiDPI displays.
    // Note: we don't change then environment if it is already set to *any* value.
    if (!getenv("QT_AUTO_SCREEN_SCALE_FACTOR")) {
        setenv("QT_AUTO_SCREEN_SCALE_FACTOR", "1", 0);
    }
    gx_jack::maybe_reexec_under_pipewire(argc, argv);
#ifdef DISABLE_NLS
// break
#elif defined(IS_MACOSX)
// break
#elif ENABLE_NLS
    bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
    bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
    textdomain(GETTEXT_PACKAGE);
#endif

    try {
    // ----------------------- init basic subsystems ----------------------
#if (GLIB_MAJOR_VERSION == 2 && GLIB_MINOR_VERSION < 32)
    if (!Glib::thread_supported()) {
        Glib::thread_init();
    }
#endif
    if (is_headless(argc, argv)) {
        mainHeadless(argc, argv);
    } else {
        mainAmp(argc, argv);
    }
    } catch (...) {
        exception_handler();
    }
    return 0;
}

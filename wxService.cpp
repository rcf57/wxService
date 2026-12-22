/**
 * @file wxService.cpp
 * @brief Entry point and integration bridge between wxWidgets and SrvLib.
 *
 * How this works:
 *  1. main() initializes wxWidgets via wxInitializer and parses command-line options.
 *  2. Windows service installation (-i) is handled directly through SrvLib's CSvrCtrl.
 *  3. Service/daemon execution and control commands are forwarded to SrvLib::ServiceMain(),
 *     which owns the main thread to interact with Windows SCM or POSIX signals.
 *  4. When the service starts, SrvLib's start callback spawns a dedicated thread that
 *     runs wxEntry(), starting ServiceApp's wxAppConsole event loop.
 *
 * @author Claudio Fabiano Rossato
 * @copyright (c) 2019-2026 Claudio Fabiano Rossato
 */

#include <iostream>
#include <signal.h>
#include <stdlib.h>
#include <thread>
#include <chrono>
#include <cstring>

#include <wx/wx.h>
#include <wx/cmdline.h>

#include "SwitchValidator.h"
#include "wxService.h"

#include "SrvLib/BaseSrv.h"
#include "SrvLib/SrvCtrl.h"
#include "SrvLib/Service.h"
#include "SrvLib/ErrCode.h"

// ============================================================================
// CUSTOMIZE HERE: Service identity and command-line options
// ============================================================================

static wxString AppName = wxS("myService");
static wxString AppDescription = wxS("My service application test");

// Descriptions stored separately so they remain alive for wxCmdLineEntryDesc.
std::vector<wxString> g_cmd_descr =
{
	_("Install the service"),
	_("Remove the service"),
	_("Enable automatic startup"),
	_("Start the service"),
	_("Stop the service"),
	_("Pause the service"),
	_("Resume the service"),
	_("Run as a console application"),
	_("Show this help")
};

static const wxCmdLineEntryDesc myCmdLineDesc[] =
{
#if defined(_WIN32) || defined(_WIN64)
	{ wxCMD_LINE_SWITCH, "i", "install",  g_cmd_descr[0], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "r", "remove",   g_cmd_descr[1], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "a", "auto",     g_cmd_descr[2], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "s", "start",    g_cmd_descr[3], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "x", "stop",     g_cmd_descr[4], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "p", "pause",    g_cmd_descr[5], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "u", "continue", g_cmd_descr[6], wxCMD_LINE_VAL_NONE, 0 },
#endif
	{ wxCMD_LINE_SWITCH, "t", "console",  g_cmd_descr[7], wxCMD_LINE_VAL_NONE, 0 },
	{ wxCMD_LINE_SWITCH, "h", "help",     g_cmd_descr[8], wxCMD_LINE_VAL_NONE, wxCMD_LINE_OPTION_HELP },
	wxCMD_LINE_DESC_END
};

// Tells wxWidgets we provide our own main() and will call wxEntry() manually.
wxIMPLEMENT_APP_NO_MAIN(ServiceApp);

// ============================================================================
// ServiceApp lifecycle (replace SampleWorkerThread with your own logic)
// ============================================================================

bool ServiceApp::OnInit()
{
	m_status = ServiceApp::Starting;

	SetAppName(AppName);
	SetAppDisplayName(AppName + " - " + AppDescription);

	// In console mode, only the console switch (-t / --console) is passed.
	if (argc == 2)
	{
		wxArrayString args = argv.GetArguments();
		m_runAsConsole = (args[1] == wxS("-t") || args[1] == wxS("--console"));
	}

	try
	{
		// Start your background worker(s) or initialize event-driven objects here.
		m_sampleWorkerThread = new SampleWorkerThread();
		if (m_sampleWorkerThread->Run() != wxTHREAD_NO_ERROR)
		{
			throw std::runtime_error("Could not create the worker thread!");
		}
	}
	catch (std::exception& e)
	{
		wxLogError(_("Failed to start application: %s"), wxString(e.what()).wx_str());
		m_status = ServiceApp::Stopped;
		return false;
	}

	m_status = ServiceApp::Running;
	return true;
}

int ServiceApp::OnExit()
{
	wxLogMessage(wxS("Stopping background worker thread..."));

	// Joinable wxThreads must be stopped via Delete() (which triggers TestDestroy()
	// and waits for Entry() to finish) before deleting the C++ object.
	if (m_sampleWorkerThread)
	{
		m_sampleWorkerThread->Delete();
		delete m_sampleWorkerThread;
		m_sampleWorkerThread = nullptr;
	}

	m_status = ServiceApp::Stopped;
	return 0;
}

// ============================================================================
// wxEntryRunner: hosts wxWidgets event loop on a dedicated thread
// ============================================================================

// SrvLib expects the main thread to remain inside ServiceMain() so it can
// handle OS service/signal events. wxEntryRunner isolates wxEntry() on its
// own thread and bridges startup/shutdown cleanly.
class wxEntryRunner
{
public:
	wxEntryRunner() : m_app_thread(nullptr) {}

	~wxEntryRunner()
	{
		Stop();
	}

	void Start()
	{
		if (m_app_thread == nullptr)
		{
			wxGetApp().SetStatus(ServiceApp::Starting);

			m_app_thread = new std::thread([&]()
				{
					try
					{
						// Use the wchar_t** overload of wxEntry() with an empty command line.
						// The char** / parameterless overloads re-initialize command-line args
						// internally, which triggers a wxWidgets assert because wxInitializer
						// already initialized them in main().
						int local_argc = 0;
						int ret = wxEntry(local_argc, (wchar_t**)nullptr);

						if (ret != 0)
						{
							wxLogError(_("Abnormal application exit: %d"), ret);
						}
					}
					catch (const std::exception& e)
					{
						wxLogError(_("Unhandled std::exception caught in wxEntry thread: %s"),
							wxString(e.what(), wxConvUTF8).wx_str());
					}
					catch (...)
					{
						wxLogError(_("!!! Unhandled unknown exception caught in wxEntry thread!"));
					}

					wxGetApp().SetStatus(ServiceApp::Stopped);
				});
		}
	}

	void Stop()
	{
		if (m_app_thread)
		{
			// Ask wxAppConsole's main loop to exit; OnExit() will run before wxEntry() returns.
			if (wxTheApp->IsMainLoopRunning())
				wxTheApp->ExitMainLoop();

			if (m_app_thread->joinable())
				m_app_thread->join();

			wxDELETE(m_app_thread);
		}
	}

private:
	std::thread* m_app_thread;
};

// ============================================================================
// Cross-platform non-blocking keyboard helpers (used in -t console mode)
// ============================================================================

#if defined(_WIN32) || defined(_WIN64)

#include <conio.h>

inline bool key_pressed() { return _kbhit() != 0; }
inline int get_char()     { return _getch(); }

#else

#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/select.h>

// Switches POSIX stdin into non-canonical, non-echo, non-blocking mode and
// automatically restores the original terminal flags on process exit.
class TerminalState
{
public:
	static TerminalState& instance()
	{
		static TerminalState s_instance;
		return s_instance;
	}

	bool initialized() const noexcept { return m_initialized; }

private:
	TerminalState()
	{
		if (tcgetattr(STDIN_FILENO, &m_oldTermios) != 0)
			return;

		m_oldFlags = fcntl(STDIN_FILENO, F_GETFL);

		termios t = m_oldTermios;
		t.c_lflag &= ~(ICANON | ECHO);

		if (tcsetattr(STDIN_FILENO, TCSANOW, &t) != 0)
			return;

		if (m_oldFlags >= 0)
			fcntl(STDIN_FILENO, F_SETFL, m_oldFlags | O_NONBLOCK);

		m_initialized = true;
	}

	~TerminalState()
	{
		if (!m_initialized)
			return;

		tcsetattr(STDIN_FILENO, TCSANOW, &m_oldTermios);

		if (m_oldFlags >= 0)
			fcntl(STDIN_FILENO, F_SETFL, m_oldFlags);
	}

private:
	bool    m_initialized{ false };
	int     m_oldFlags{ -1 };
	termios m_oldTermios{};
};

inline bool key_pressed()
{
	auto& term = TerminalState::instance();
	if (!term.initialized())
		return false;

	fd_set readfds;
	FD_ZERO(&readfds);
	FD_SET(STDIN_FILENO, &readfds);

	timeval timeout{};
	return select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, &timeout) > 0;
}

inline int get_char()
{
	auto& term = TerminalState::instance();
	if (!term.initialized())
		return -1;

	unsigned char c;
	if (read(STDIN_FILENO, &c, 1) == 1)
		return static_cast<int>(c);

	return -1;
}

#endif

// ============================================================================
// Main entry point
// ============================================================================

int main(int argc, char** argv)
{
	// Creates the global ServiceApp instance (from wxIMPLEMENT_APP_NO_MAIN) and
	// initializes wxWidgets subsystems (command line, paths, logging, etc.).
	wxInitializer initializer(argc, argv);

	if (!initializer.IsOk())
	{
		wxLogError(_("Failed to initialize wxWidgets. Aborting."));
		return -1;
	}

	// Parse command-line options.
	wxCmdLineParser cmdLineParser(myCmdLineDesc);
	cmdLineParser.SetLogo(AppName + wxS(" - ") + AppDescription);
	cmdLineParser.SetCmdLine(argc, argv);

	int parseResult = cmdLineParser.Parse();
	if (parseResult != 0)
	{
		// Parse() returns -1 when --help was shown, or > 0 on syntax errors.
		wxSleep(3);
		return 0;
	}

	bool hasConsoleFlag = cmdLineParser.Found("t");
	CmdValidationResult commandResult;

#if defined(_WIN32) || defined(_WIN64)
	commandResult = ValidateAndOrderCommands(cmdLineParser);

	if (!commandResult.ok)
	{
		if (!hasConsoleFlag)
			wxLogError(_("Command line error: %s"), commandResult.error);
		else
		{
			std::wcerr << _("Command line error: ") << commandResult.error << std::endl;
			cmdLineParser.Usage();
		}

		return -1;
	}
#else
	// On Linux, running without -t means SrvLib runs as a daemon.
	commandResult.ok = true;
	if (hasConsoleFlag)
		commandResult.ordered.push_back(CmdType::CONSOLE);
#endif

	wxEntryRunner wxRunner;
	SrvParam svParam;

#if defined(_WIN32) || defined(_WIN64)
	svParam.szDspName = AppName.ToStdWstring();
	svParam.szDescribe = AppDescription.ToStdWstring(); // Shown in Windows Services (services.msc)
#endif
	svParam.szSrvName = AppName.ToStdWstring();

	// Called by SrvLib when starting the service or entering console mode.
	svParam.fnStartCallBack = [&]()
	{
		wxRunner.Start();

		// Wait up to 30 seconds for ServiceApp::OnInit() to finish.
		auto start = std::chrono::steady_clock::now();
		while (wxGetApp().IsStarting())
		{
			if (std::chrono::steady_clock::now() - start > std::chrono::seconds(30))
			{
				wxLogError(_("Application startup timeout."));
				return -1;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}

		return wxGetApp().IsRunning() ? 0 : -1;
	};

	// Called by SrvLib on stop request (SCM Stop, SIGTERM, or console exit).
	svParam.fnStopCallBack = [&]() noexcept
	{
		wxRunner.Stop();
	};

	// Called by SrvLib on POSIX user signals (e.g. SIGHUP for config reload).
	svParam.fnSignalCallBack = []() noexcept
	{
		// Add custom signal handling here if needed.
	};

#if defined(_WIN32) || defined(_WIN64)
	// Optional Windows SCM pause/continue hooks.
	svParam.fnPauseCallBack = []() noexcept { return 0; };
	svParam.fnContinueCallBack = []() noexcept { return 0; };
#endif

	// Called by SrvLib when running in interactive console mode (-t).
	// Keeps the foreground UI alive until the user presses CTRL+E or the service stops.
	svParam.fnConsoleCallBack = [](const std::atomic<bool>* pIsStarted,
		const std::atomic<bool>* pIsStopped) noexcept
	{
		std::wcout << L"\n==============================================================";
		std::wcout << L"\n  " << AppName.ToStdWstring() << L" - Interactive Console Mode";
		std::wcout << L"\n==============================================================";
		std::wcout << L"\n  Description : " << AppDescription.ToStdWstring();
		std::wcout << L"\n  Process ID  : " << wxGetProcessId();
		std::wcout << L"\n  wxWidgets   : " << wxVERSION_NUM_STRING;
		std::wcout << L"\n  Log File    : service_worker.log";
		std::wcout << L"\n--------------------------------------------------------------";
		std::wcout << L"\n  Starting background engine, please wait...\n" << std::flush;

		std::this_thread::sleep_for(std::chrono::milliseconds(400));
		std::wcout << "\n";

		const wchar_t spinner[] = L"\\|/-";
		int spinnerIdx = 0;

		while (!*pIsStopped)
		{
			if (key_pressed())
			{
				// Exit console mode on CTRL+E (ASCII 0x05)
				if (get_char() == 5)
					break;
			}

			if (*pIsStarted)
			{
				std::wcout << L"\rPress CTRL+E to exit " << spinner[spinnerIdx++] << std::flush;
				if (spinnerIdx > 3)
					spinnerIdx = 0;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}

		std::wcout << "\n";
	};

#if defined(_WIN32) || defined(_WIN64)
	// Handle Windows service installation separately via CSvrCtrl so we can set
	// display name, description, and startup type (manual vs. automatic).
	if (commandResult.ordered[0] == CmdType::INSTALL)
	{
		int mode = SERVICE_DEMAND_START;
		if (commandResult.ordered.size() > 1 && commandResult.ordered[1] == CmdType::AUTOSTART)
			mode = SERVICE_AUTO_START;

		int ret = CSvrCtrl().Install(SERVICE_WIN32_OWN_PROCESS, mode, L"",
			svParam.szSrvName.c_str(), svParam.szDspName.c_str(), svParam.szDescribe.c_str());

		if (ret != 0)
		{
			if (!hasConsoleFlag)
				wxLogError(_("Service installation failed (code %d)"), ret);
			else
				std::wcerr << _("Service installation failed: ") << ret << std::endl;
		}
		else
		{
			if (!hasConsoleFlag)
				wxLogMessage(_("Service installed successfully."));
			else
				std::wcout << _("Service installed successfully.") << std::endl;
		}

		return ret;
	}
#endif

	// Translate wxService's public switches into the internal flags expected by SrvLib.
	int _argc = 1;
	const char* _argv[10];
	std::memset(_argv, 0, sizeof(_argv));
	_argv[0] = argv[0];

	for (size_t i = 0; i < commandResult.ordered.size(); ++i)
	{
		switch (commandResult.ordered[i])
		{
#if defined(_WIN32) || defined(_WIN64)
			case CmdType::REMOVE:    _argv[_argc++] = "-r"; break;
			case CmdType::AUTOSTART: break; // Handled during installation above
			case CmdType::START:     _argv[_argc++] = "-s"; break;
			case CmdType::STOP:      _argv[_argc++] = "-e"; break;
			case CmdType::PAUSE:     _argv[_argc++] = "-p"; break;
			case CmdType::RESUME:    _argv[_argc++] = "-c"; break;
#endif
			case CmdType::CONSOLE:   _argv[_argc++] = "-f"; break;
			default:                 break;
		}
	}

	// Hand over control to SrvLib.
	int serviceResult = ServiceMain(_argc, _argv, svParam);

	// Interpret SrvLib's return code to report success/failure accurately.
	bool is_start_op = false;
	for (int i = 1; i < _argc; ++i)
	{
		if (strcmp(_argv[i], "-s") == 0)
		{
			is_start_op = true;
			break;
		}
	}

	bool success = false;
	if (serviceResult == SVR_SUCCESS)
	{
		success = true;
	}
	else if (serviceResult == SVR_ELEVATION_EXIT)
	{
		// Process restarted itself with elevated privileges (UAC); exit cleanly.
		return 0;
	}
	else if (is_start_op && serviceResult == SVR_STATE_RUNNING)
	{
		success = true;
	}
	else if (serviceResult < 0 || (is_start_op && serviceResult == SVR_ERR_START_TIMEOUT))
	{
		success = false;
	}

	if (!success)
	{
		wxLogError(_("Service operation failed (code %d)."), serviceResult);
		if (hasConsoleFlag)
			std::wcerr << _("Service operation failed: ") << serviceResult << std::endl;
		return -1;
	}

	return 0;
}
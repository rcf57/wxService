/**
 * @file wxService.h
 * @brief Main wxWidgets application class for the service.
 *
 * Customize ServiceApp::OnInit() and ServiceApp::OnExit() to initialize and
 * tear down your own application logic (worker threads, timers, sockets, etc.).
 *
 * @author Claudio Fabiano Rossato
 * @copyright (c) 2019-2026 Claudio Fabiano Rossato
 */

#pragma once

#include <wx/app.h>
#include <atomic>
#include "WorkerThread.h"

/**
 * Main wxWidgets application class representing the service engine.
 *
 * Inherits from wxAppConsole so the application can run headless without a GUI
 * event loop, while still supporting wxWidgets features (threads, timers, IPC,
 * logging, file I/O, etc.).
 */
class ServiceApp : public wxAppConsole
{
public:
	ServiceApp() :
		m_status(ServiceApp::Stopped),
		m_runAsConsole(false),
		m_sampleWorkerThread(nullptr)
	{}

	~ServiceApp() override = default;

	// Lifecycle states polled by SrvLib callbacks during startup and shutdown.
	enum Status
	{
		Stopped,   // Application is stopped or failed to start
		Starting,  // OnInit() is currently executing
		Running,   // Application initialized successfully and event loop is active
	};

	// Called by wxEntry() at startup. Create and start your worker threads/services here.
	bool OnInit() override;

	// Called before wxEntry() exits. Signal workers to stop and join/clean them up here.
	int OnExit() override;

	// Thread-safe status helpers (read by SrvLib controller thread, updated by wxEntry thread).
	bool IsStarting() const { return m_status == Starting; }
	bool IsRunning()  const { return m_status == Running; }
	bool IsStopped()  const { return m_status == Stopped; }
	void SetStatus(Status status) { m_status = status; }

	// Returns true when launched interactively with -t / --console.
	bool IsRunningAsConsole() const { return m_runAsConsole; }

private:
	std::atomic<Status> m_status;            // Atomic because accessed across controller and wxEntry threads
	bool m_runAsConsole;                     // Console vs. background service/daemon mode
	SampleWorkerThread* m_sampleWorkerThread; // Replace with your own application worker(s)
};

wxDECLARE_APP(ServiceApp);
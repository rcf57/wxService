/**
 * @file WorkerThread.h
 * @brief Simple background worker thread example.
 *
 * This file implements a mock background thread to demonstrate how a wxWidgets
 * console application or service can perform asynchronous tasks without blocking
 * the main event loop.
 *
 * @note This is a demonstration class and is meant to be replaced by actual
 *       application logic.
 *
 * @author Claudio Fabiano Rossato
 * @date 2026
 */

#ifndef WORKER_THREAD_H
#define WORKER_THREAD_H

#include <wx/thread.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/datetime.h>

/**
 * @class SampleWorkerThread
 * @brief A standard joinable wxThread that periodically performs background work.
 *
 * This thread simulates a service payload by writing a heartbeat message 
 * to a text log file every few seconds.
 */
class SampleWorkerThread : public wxThread
{
public:
    /**
     * @brief Constructor.
     * 
     * We initialize the thread as a JOINABLE thread. This allows the main 
     * application thread to safely wait (join) for this thread to terminate 
     * during the shutdown phase.
     */
    SampleWorkerThread() : wxThread(wxTHREAD_JOINABLE) {}

protected:
    /**
     * @brief The thread entry point.
     * 
     * This method runs in a separate thread context. It performs the background
     * work inside a loop that periodically checks if the thread has been
     * requested to terminate via TestDestroy().
     * 
     * @return Thread exit code.
     */
    ExitCode Entry() override
    {
        /*
         * SECURITY & PERMISSIONS NOTE:
         * By default, we place the log file in the same directory as the executable.
         * While this is highly convenient for quick local testing and debugging,
         * it is an anti-pattern for production services:
         * 
         * - On Windows, if installed in "C:\Program Files\", write operations will 
         *   fail due to UAC restrictions unless running with administrative privileges.
         * - On Linux, system directories like "/usr/bin/" are read-only for standard users.
         * 
         * For a production environment, consider redirecting logs to a dedicated directory:
         * - Temporary Folder: wxStandardPaths::Get().GetTempDir()
         * - User Data Folder: wxStandardPaths::Get().GetAppDocumentsDir()
         * - Linux System Logs: /var/log/
         */
        wxString exePath = wxStandardPaths::Get().GetExecutablePath();
        wxFileName logFn(exePath);
        logFn.SetFullName(wxS("service_worker.log"));
        wxString logPath = logFn.GetFullPath();

        wxFile logFile;
        
        // Loop until the main thread calls Delete() on this object.
        while (!TestDestroy())
        {
            if (logFile.Open(logPath, wxFile::write_append))
            {
                wxDateTime now = wxDateTime::Now();
                wxString msg = now.FormatISOCombined(' ') + wxS(" - Service background heartbeat.\n");
                logFile.Write(msg);
                logFile.Close();
            }

            /*
             * We use wxThread::Sleep instead of std::this_thread::sleep_for because
             * wxThread::Sleep is automatically interrupted and returns immediately
             * if another thread calls Delete() on this thread, ensuring a fast and
             * clean shutdown of the service.
             */
            this->Sleep(5000); 
        }

        return static_cast<ExitCode>(0);
    }
};

#endif // WORKER_THREAD_H
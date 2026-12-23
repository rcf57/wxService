/* Copyright (C) 2016-2020 Thomas Hauck - All Rights Reserved.

   Distributed under MIT license.
   See file LICENSE for detail or copy at https://opensource.org/licenses/MIT

   The author would be happy if changes and
   improvements were reported back to him.

   Author:  Thomas Hauck
   Email:   Thomas@fam-hauck.de
*/

#include "Service.h"

#include <iostream>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <signal.h>
#include <atomic>

#if defined(_WIN32) || defined(_WIN64)
#include <Windows.h>
#include <VersionHelpers.h>
#include <shellapi.h>
#include <conio.h>
#include "BaseSrv.h"
#include "SrvCtrl.h"
#include "Psapi.h"
#else
#include <fcntl.h>
#include <memory>
#include <thread>
#include <condition_variable>
#include <syslog.h>
#include <termios.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cstdlib>
class CBaseSrv
{
public:
	explicit CBaseSrv(const wchar_t *) {}
	virtual ~CBaseSrv() {}
	virtual int Run(void)
	{
		Start();
		return 0;
	}
	virtual void Start(void) = 0;
	virtual void Stop(void) = 0;
	virtual void RunConsoleMode(void) noexcept {}
};
#endif

using namespace std;

/**
 * @brief Service implementation supporting both service and console execution modes.
 *
 * This class implements the application lifecycle logic on top of CBaseSrv.
 * It can run either as an operating system service or as a console application,
 * depending on the execution context.
 *
 * The service lifecycle is driven by callbacks provided through @ref SrvParam,
 * allowing the application-specific logic to be injected without modifying
 * the service infrastructure.
 *
 * The class is implemented as a singleton and is thread-safe with respect
 * to start/stop state handling.
 */
class Service : public CBaseSrv
{
public:
	/**
	 * @brief Returns the singleton instance of the Service.
	 *
	 * On first invocation, the instance is created using the provided
	 * service parameters. Subsequent calls ignore the parameter.
	 *
	 * @param SrvPara Pointer to service parameters used during initialization.
	 * @return Reference to the singleton Service instance.
	 */
	static Service &GetInstance(const SrvParam *SrvPara = nullptr)
	{
		if (SrvPara == nullptr && s_pInstance == nullptr)
			throw std::runtime_error("Wrong init, the first call to GetInstance must have a address of a SrvPara struct");
		if (SrvPara == nullptr)
			return *s_pInstance;
		if (s_pInstance == nullptr)
			s_pInstance = Service::factory(SrvPara);
		return *s_pInstance;
	}

	/**
	 * @brief Starts the main service execution.
	 *
	 * This method executes the start callback (if provided) and then blocks
	 * until a stop request is received. It is typically executed in a
	 * dedicated worker thread.
	 *
	 * The method returns only after the service has been stopped and the
	 * stop callback has been executed.
	 */
	void Start() override
	{
		m_bIsStopped = false;
		m_bIsStarted = false;

		if (fnStartCallBack != nullptr)
		{
			if (fnStartCallBack())
				Stop();
			else
				m_bIsStarted = true;
		}

		unique_lock<mutex> lock(m_mxStop);
		m_cvStop.wait(lock, [&]()
					  { return m_stopRequested; });

		if (fnStopCallBack != nullptr)
			fnStopCallBack();

		m_bIsStarted = false;
		m_bIsStopped = true;
	}

	/**
	 * @brief Requests service termination.
	 *
	 * This method signals the service to stop and unblocks the execution
	 * thread waiting in @ref Start().
	 *
	 * The call is asynchronous and returns immediately.
	 */
	void Stop() noexcept override
	{
		m_stopRequested = true;
		m_cvStop.notify_all();
	}

	/**
	 * @brief Invokes the signal callback.
	 *
	 * This method is typically called from a signal handler to notify
	 * the application about an external signal (e.g. CTRL+C, SIGHUP).
	 */
	void CallSignalCallback()
	{
		if (fnSignalCallBack != nullptr)
			fnSignalCallBack();
	}

	/**
	 * @brief Checks whether the service has been stopped.
	 *
	 * @return true if the service is stopped, false otherwise.
	 */
	bool IsStopped() noexcept
	{
		return m_bIsStopped;
	}

	/**
	 * @brief Checks whether the service has been started.
	 *
	 * @return true if the service is currently running.
	 */
	bool IsStarted() noexcept
	{
		return m_bIsStarted;
	}

	/**
	 * @brief Static signal handler entry point.
	 *
	 * Dispatches operating system signals to the appropriate service
	 * callbacks depending on the platform.
	 *
	 * @param iSignal Received signal identifier.
	 */
	static void SignalHandler(int iSignal)
	{
#if defined(_WIN32) || defined(_WIN64)
		if (iSignal == SIGINT)
		{
			Service::GetInstance().CallSignalCallback();
			signal(SIGINT, Service::SignalHandler);
		}
#else
		if (iSignal == SIGQUIT)
			Service::GetInstance().Stop();
		else if (iSignal == SIGHUP)
			Service::GetInstance().CallSignalCallback();
#endif
	}

	/**
	 * @brief Factory method used to create the Service instance.
	 *
	 * This method enables controlled construction of the singleton
	 * using a private constructor.
	 *
	 * @param SrvPara Pointer to service parameters.
	 * @return Unique pointer to a newly created Service instance.
	 */
	static std::unique_ptr<Service> factory(const SrvParam *SrvPara = nullptr)
	{
		struct EnableMaker : public Service
		{
			explicit EnableMaker(const SrvParam *SrvPara = nullptr) : Service(SrvPara)
			{
			}
			using Service::Service;
		};

		
		return std::make_unique<EnableMaker>(SrvPara);
	}

#if defined(_WIN32) || defined(_WIN64)
	/**
	 * @brief Pauses the service execution.
	 *
	 * The pause operation is allowed only when the service is running.
	 * If a pause callback is provided, it is executed before entering
	 * the paused state.
	 */
	void Pause() noexcept override
	{
		if (!m_bIsStarted)
			return; // Non si può mettere in pausa se non è avviato.

		if (fnPauseCallBack != nullptr)
		{
			if (fnPauseCallBack() != 0) // Esecuzione della callback
			{
				// Fallimento nella messa in pausa
				return;
			}
		}
		m_bIsPaused = true;
		return; // Successo
	}

	/**
	 * @brief Resumes service execution from a paused state.
	 *
	 * The continue operation is allowed only when the service is paused.
	 * If a continue callback is provided, it is executed before resuming.
	 */
	void Continue() noexcept override
	{
		if (!m_bIsPaused)
			return; // Non si può continuare se non è in pausa.

		if (fnContinueCallBack != nullptr)
		{
			if (fnContinueCallBack() != 0) // Esecuzione della callback
			{
				// Fallimento nel riprendere
				return;
			}
		}
		m_bIsPaused = false;
		return; // Successo
	}

	/**
	 * @brief Indicates whether the service supports the Pause and Continue controls.
	 *
	 * When this method returns true, the service is expected to handle
	 * SERVICE_CONTROL_PAUSE and SERVICE_CONTROL_CONTINUE control codes.
	 *
	 * @return true if the service supports both Pause and Continue operations;
	 *         false otherwise.
	 */
	bool SupportsPauseAndContinue() const noexcept override
	{
		return fnPauseCallBack != nullptr && fnContinueCallBack != nullptr;
	}

	/**
	 * @brief Checks whether the service is currently paused.
	 *
	 * @return true if the service is paused, false otherwise.
	 */
	bool IsPaused() noexcept
	{
		return m_bIsPaused;
	}

#endif

	/**
	 * @brief Runs the service in console mode.
	 *
	 * This method invokes the console callback, which is expected to
	 * handle user interaction and block until the application terminates.
	 *
	 * The callback receives pointers to the service start/stop state flags.
	 */
	void RunConsoleMode() noexcept override
	{
		if (fnConsoleCallBack)
			fnConsoleCallBack(&m_bIsStarted, &m_bIsStopped);
	}

private:
	/**
	 * @brief Constructs the Service instance.
	 *
	 * The constructor is private to enforce singleton usage.
	 * Service parameters are used to initialize callbacks and
	 * service metadata.
	 *
	 * @param SrvPara Pointer to service parameters.
	 */
	explicit Service(const SrvParam *SrvPara)
		: CBaseSrv(SrvPara->szSrvName.c_str()),
		  m_stopRequested(false),
		  m_bIsStopped(true),
		  m_bIsStarted(true),
		  fnStartCallBack(SrvPara->fnStartCallBack),
		  fnStopCallBack(SrvPara->fnStopCallBack),
		  fnSignalCallBack(SrvPara->fnSignalCallBack),
#if defined(_WIN32) || defined(_WIN64)
		  fnPauseCallBack(SrvPara->fnPauseCallBack),
		  fnContinueCallBack(SrvPara->fnContinueCallBack),
		  m_bIsPaused(false), // Nuovo stato
#endif
		  fnConsoleCallBack(SrvPara->fnConsoleCallBack)
	{
	}

private:
	static std::unique_ptr<Service> s_pInstance; ///< Singleton instance

	bool m_stopRequested;			///< Internal stop request flag
	std::atomic<bool> m_bIsStopped; ///< Service stopped state
	std::atomic<bool> m_bIsStarted; ///< Service started state

	std::mutex m_mxStop;			  ///< Stop synchronization mutex
	std::condition_variable m_cvStop; ///< Stop condition variable

	std::function<int()> fnStartCallBack;	///< Start callback
	std::function<void()> fnStopCallBack;	///< Stop callback
	std::function<void()> fnSignalCallBack; ///< Signal callback
#if defined(_WIN32) || defined(_WIN64)
	std::function<int()> fnPauseCallBack;	 ///< Pause callback
	std::function<int()> fnContinueCallBack; ///< Continue callback
	std::atomic<bool> m_bIsPaused;			 ///< Service paused state
#endif
	/**
	 * @brief Console execution callback.
	 *
	 * Receives pointers to the service start and stop state flags
	 * and is responsible for console interaction.
	 */
	std::function<void(const std::atomic<bool> *pIsStarted, const std::atomic<bool> *pIsStopped)> fnConsoleCallBack;
};

unique_ptr<Service> Service::s_pInstance;

#if defined(_WIN32) || defined(_WIN64)
DWORD WINAPI RemoteThreadProc(LPVOID /* lpParameter*/) noexcept
{
	return raise(SIGINT);
}
#endif

int ServiceMain(int argc, const char *argv[], const SrvParam &SrvPara)
{
#if defined(_WIN32) || defined(_WIN64)
	signal(SIGINT, Service::SignalHandler);
#else
	signal(SIGHUP, Service::SignalHandler);
	signal(SIGQUIT, Service::SignalHandler);

	auto fnWS2S = [](const wstring &src) -> string
	{
		string strDst(src.size() * 4, 0);
		size_t nWritten = wcstombs(&strDst[0], src.c_str(), src.size() * 4);
		strDst.resize(nWritten > 0 && nWritten < src.size() * 4 ? nWritten : 0);
		return strDst;
	};

	string strSrvName = fnWS2S(SrvPara.szSrvName);
	char *szEnv = getenv("RUNTIME_DIRECTORY");
	string strRunTimeDir = szEnv != nullptr ? szEnv : "/var/run/";

	auto fnSendSignal = [](int iSignal)
	{
		const pid_t nMyId = getpid();
		string strMyName(64, 0);
		FILE *fp = fopen("/proc/self/comm", "r");
		if (fp)
		{
			if (fgets(&strMyName[0], strMyName.size(), fp) != NULL)
			{
				strMyName.erase(strMyName.find_last_not_of('\0') + 1);
				strMyName.erase(strMyName.find_last_not_of('\n') + 1);
			}
			fclose(fp);
		}

		DIR *dir = opendir("/proc");
		if (dir != nullptr)
		{
			struct dirent *ent;
			char *endptr;

			while ((ent = readdir(dir)) != NULL)
			{
				// if endptr is not a null character, the directory is not entirely numeric, so ignore it
				long lpid = strtol(ent->d_name, &endptr, 10);
				if (*endptr != '\0')
					continue;

				// if the number is our own pid we ignore it
				if (static_cast<pid_t>(lpid) == nMyId)
					continue;

				// try to open the cmdline file
				FILE *fp = fopen(string("/proc/" + to_string(lpid) + "/comm").c_str(), "r");
				if (fp != nullptr)
				{
					string strName(64, 0);
					if (fgets(&strName[0], strName.size(), fp) != NULL)
					{
						strName.erase(strName.find_last_not_of('\0') + 1);
						strName.erase(strName.find_last_not_of('\n') + 1);
						if (strName == strMyName)
						{
							// wcout << strName.c_str() << L" = " << (pid_t)lpid << endl;
							kill(static_cast<pid_t>(lpid), iSignal);
							break;
						}
					}
					fclose(fp);
				}
			}
			closedir(dir);
		}
	};
#endif

	int iRet{0};

	if (argc > 1)
	{
		while (++argv, --argc)
		{
			if (argv[0][0] == '-')
			{
				switch ((argv[0][1] & 0xdf))
				{
#if defined(_WIN32) || defined(_WIN64)
				case 'I':
					iRet = CSvrCtrl().Install(SrvPara.szSrvName.c_str(),
											  SrvPara.szDspName.c_str(), SrvPara.szDescribe.c_str());
					break;

				case 'R':
					iRet = CSvrCtrl().Remove(SrvPara.szSrvName.c_str());
					break;

				case 'S':
					iRet = CSvrCtrl().Start(SrvPara.szSrvName.c_str());
					break;
#endif
				case 'E':
#if defined(_WIN32) || defined(_WIN64)
					iRet = CSvrCtrl().Stop(SrvPara.szSrvName.c_str());
#else
					fnSendSignal(SIGQUIT);
					struct stat st;
					while (stat(std::string(strRunTimeDir + "/" + strSrvName + ".pid").c_str(), &st) == 0)
						std::this_thread::sleep_for(std::chrono::milliseconds(100));
#endif
					break;
#if defined(_WIN32) || defined(_WIN64)
				case 'P':
					iRet = CSvrCtrl().Pause(SrvPara.szSrvName.c_str());
					break;

				case 'C':
					iRet = CSvrCtrl().Continue(SrvPara.szSrvName.c_str());
					break;
#endif
				case 'F':
				{
					// Initialize service singleton
					Service::GetInstance(&SrvPara);

					// Run service logic in a background thread
					std::thread th([&]()
								   { Service::GetInstance().Start(); });

					// Enter blocking console mode (handles user interaction)
					Service::GetInstance().RunConsoleMode();

					// Request service shutdown if not already stopped
					if (!Service::GetInstance().IsStopped())
						Service::GetInstance().Stop();

					// Wait for service thread completion
					if (th.joinable())
						th.join();
				}
				break;
				case 'K':
#if defined(_WIN32) || defined(_WIN64)
				{
					function<bool()> IsElevated = []() -> bool
					{
						if (!IsWindowsVistaOrGreater())
							return false;

						// check if elevated on Vista and 7
						HANDLE Token{nullptr};
						TOKEN_ELEVATION Elevation{0}; // Token type only available with Vista/7
						DWORD ReturnSize{0};

						if (!OpenProcessToken(GetCurrentProcess(), TOKEN_READ, &Token) ||
							!GetTokenInformation(Token, TokenElevation, &Elevation, sizeof(Elevation), &ReturnSize))
							return false;

						if (Elevation.TokenIsElevated) // process is elevated
							return false;

						wstring FileName(MAX_PATH, 0);
						GetModuleFileName(nullptr, &FileName[0], MAX_PATH);
						FileName.erase(FileName.find_first_of(L'\0'));
						wstring pStrCmdLine = GetCommandLine();

						size_t nPos = pStrCmdLine.find(FileName);
						if (nPos != string::npos)
						{
							nPos += pStrCmdLine.substr(nPos + FileName.size()).find_first_of(L' ') + 1 + FileName.size();
							pStrCmdLine.erase(0, nPos);
						}

						SHELLEXECUTEINFO Info;
						Info.hwnd = nullptr;
						Info.cbSize = sizeof(Info);
						Info.fMask = 0;
						Info.hwnd = nullptr;
						Info.lpVerb = L"runas";
						Info.lpFile = &FileName[0];
						Info.lpParameters = &pStrCmdLine[0];
						Info.lpDirectory = nullptr;
						Info.nShow = 0; // SW_HIDE;
						Info.hInstApp = nullptr;
						while (!ShellExecuteEx(&Info))
							;

						return true;
					};
					if (IsElevated() == true)
						break;

					function<bool()> AdjustToken = []() -> bool
					{
						TOKEN_PRIVILEGES tp{0, {{{0, 0}, 0}}};
						LUID luid{0, 0};

						if (!LookupPrivilegeValue(nullptr,			   // lookup privilege on local system
												  L"SeDebugPrivilege", // privilege to lookup
												  &luid))			   // receives LUID of privilege
						{
							wcout << L"LookupPrivilegeValue error: " << GetLastError() << L"\r\n";
							return false;
						}

						tp.PrivilegeCount = 1;
						tp.Privileges[0].Luid = luid;
						tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

						// Enable the privilege or disable all privileges.

						HANDLE ProcessHandle = GetCurrentProcess();
						HANDLE TokenHandle;
						OpenProcessToken(ProcessHandle, TOKEN_ALL_ACCESS, &TokenHandle);
						const BOOL bRes = AdjustTokenPrivileges(TokenHandle, FALSE, &tp, sizeof(TOKEN_PRIVILEGES), static_cast<PTOKEN_PRIVILEGES>(nullptr), static_cast<PDWORD>(nullptr));
						CloseHandle(TokenHandle);

						if (!bRes)
						{
							wcout << L"AdjustTokenPrivileges error: " << GetLastError() << L"\r\n";
							return false;
						}

						if (GetLastError() == ERROR_NOT_ALL_ASSIGNED)
						{
							wcout << L"The token does not have the specified privilege.\r\n";
							return false;
						}
						return true;
					};
					if (AdjustToken() == false)
						break;

					wstring strPath(MAX_PATH, 0);
					GetModuleFileName(nullptr, &strPath[0], MAX_PATH);
					strPath.erase(strPath.find_first_of(L'\0'));
					strPath.erase(0, strPath.find_last_of(L'\\') + 1);

					if (strPath.empty() == false)
					{
						DWORD dwInitSize{1024};
						DWORD dwIdReturned{0};
						unique_ptr<DWORD[]> pBuffer = make_unique<DWORD[]>(dwInitSize);
						while (dwInitSize < 16384 && EnumProcesses(pBuffer.get(), sizeof(DWORD) * dwInitSize, &dwIdReturned) != 0)
						{
							if (dwIdReturned == sizeof(DWORD) * dwInitSize) // Buffer to small
							{
								dwInitSize *= 2;
								pBuffer = make_unique<DWORD[]>(dwInitSize);
								continue;
							}
							dwIdReturned /= sizeof(DWORD);

							for (DWORD n = 0; n < dwIdReturned; ++n)
							{
								HANDLE hProcess = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pBuffer[n]);
								if (hProcess != nullptr)
								{
									wstring strEnumPath(MAX_PATH, 0);
									if (GetModuleBaseName(hProcess, nullptr, &strEnumPath[0], MAX_PATH) > 0)
										strEnumPath.erase(strEnumPath.find_first_of(L'\0'));
									else
									{
										strEnumPath.erase(GetProcessImageFileName(hProcess, &strEnumPath[0], MAX_PATH));
										strEnumPath.erase(0, strEnumPath.find_last_of('\\') + 1);
									}

									if (strEnumPath.empty() == false && strEnumPath == strPath) // Same Name
									{
										if (GetCurrentProcessId() != pBuffer[n]) // but other process
										{
											HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0, RemoteThreadProc, nullptr, 0, nullptr);
											CloseHandle(hProcess);
											DWORD dwExitCode;
											while (GetExitCodeThread(hThread, &dwExitCode) && dwExitCode == STILL_ACTIVE)
												this_thread::sleep_for(chrono::milliseconds(10));
											CloseHandle(hThread);
											break;
										}
									}
									CloseHandle(hProcess);
								}
							}
							break;
						}
					}
				}
#else
					fnSendSignal(SIGHUP);
#endif
				break;

				case 'H':
				case '?':
					wcout << L"\r\n";
#if defined(_WIN32) || defined(_WIN64)
					wcout << L"-i   Install the system service\r\n";
					wcout << L"-r   Removes the system service\r\n";
					wcout << L"-s   Starts the system service\r\n";
					wcout << L"-e   Shuts down the system service\r\n";
					wcout << L"-p   System service is paused (pause)\r\n";
					wcout << L"-c   System service will continue (Continue)\r\n";
#endif
					wcout << L"-f   Start the application as a console application\r\n";
					wcout << L"-k   Reload configuration\r\n";
					wcout << L"-h   Show this help\r\n";
					return iRet;
				}
			}
		}
	}
	else
	{
#if !defined(_WIN32) && !defined(_WIN64)
		// Set our Logging Mask and open the Log
		setlogmask(LOG_UPTO(LOG_NOTICE));
		openlog(strSrvName.c_str(), LOG_CONS | LOG_NDELAY | LOG_PERROR | LOG_PID, LOG_USER);

		syslog(LOG_NOTICE, "%s", string("Starting " + strSrvName).c_str());

		// Fork the Parent Process
		pid_t pid = fork();

		if (pid < 0)
			exit(EXIT_FAILURE);

		// We got a good pid, Close the Parent Process
		if (pid > 0)
			return iRet;

		// Create a new Signature Id for our child
		pid_t sid = setsid();
		if (sid < 0)
			exit(EXIT_FAILURE);

		// Fork second time the Process
		pid = fork();

		if (pid < 0)
			exit(EXIT_FAILURE);

		// We got a good pid, Close the Parent Process
		if (pid > 0)
			return iRet;

		int fdPidFile = open(std::string(strRunTimeDir + "/" + strSrvName + ".pid").c_str(), O_CREAT | O_RDWR, S_IRWXU | S_IRWXG | S_IRWXO);
	
		if (fdPidFile >= 0)
		{
			std::string strTmp = std::to_string(getpid()) + "\n";
			ssize_t written = write(fdPidFile, strTmp.c_str(), strTmp.size());
			close(fdPidFile);

			if (written < 0)
			{
				exit(EXIT_FAILURE);
			}			
		}

		// Change File Mask
		umask(0);

		// Close Standard File Descriptors
		close(STDIN_FILENO);
		close(STDOUT_FILENO);
		close(STDERR_FILENO);
#endif
		Service::GetInstance(&SrvPara);
		iRet = Service::GetInstance().Run();
#if !defined(_WIN32) && !defined(_WIN64)
		syslog(LOG_NOTICE, "%s", string(strSrvName + " gestoppt").c_str());
		unlink(std::string(strRunTimeDir + "/" + strSrvName + ".pid").c_str());
#endif
	}

	return iRet;
}

void ServiceAbort()
{
	Service::GetInstance().Stop();
}

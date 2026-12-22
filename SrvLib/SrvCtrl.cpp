/* Copyright (C) 2016-2020 Thomas Hauck - All Rights Reserved.

   Distributed under MIT license.
   See file LICENSE for detail or copy at https://opensource.org/licenses/MIT

   The author would be happy if changes and
   improvements were reported back to him.

   Author:  Thomas Hauck
   Email:   Thomas@fam-hauck.de
*/

#if defined(_WIN32) || defined(_WIN64)
#include "SrvCtrl.h"

#include <shellapi.h>
#include <string>
#include <VersionHelpers.h>
#include "errcode.h"
#include <iostream>

/**
 * @file SvrCtrl.cpp
 * @brief Implementation of CSvrCtrl, responsible for installing, removing, and controlling Windows services.
 */

using namespace std;

// Initializes the Service Control Manager handle with full access.
CSvrCtrl::CSvrCtrl(void) noexcept : m_hSCManager(OpenSCManager(
	nullptr,                 // Local machine
	nullptr,                 // ServicesActive database
	SC_MANAGER_ALL_ACCESS))  // Full access rights
{
}

// Ensures the SCManager handle is properly released.
CSvrCtrl::~CSvrCtrl(void)
{
	if (m_hSCManager != nullptr)
		CloseServiceHandle(m_hSCManager);
}

// Installs a standard auto‑start service using the current executable.
int CSvrCtrl::Install(const wchar_t* szSvrName,
	const wchar_t* szDisplayName, const wchar_t* szDescription)
{
	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	wchar_t szPath[MAX_PATH];

	// Retrieve path of the current executable.
	if (GetModuleFileName(nullptr, &szPath[0], MAX_PATH) == 0)
		return SVR_ERR_GET_MODULE_PATH;

	// Create the service entry in SCM.
	SC_HANDLE schService = CreateService(
		m_hSCManager, szSvrName, szDisplayName, SERVICE_ALL_ACCESS,
		SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL,
		&szPath[0], nullptr, nullptr, nullptr, nullptr, nullptr);

	if (schService == nullptr)
		return SVR_ERR_CREATE_SERVICE;

	CloseServiceHandle(schService);

	// Optional: assign the service description.
	if (szDescription != nullptr)
		SetServiceDescription(szSvrName, szDescription);

	return SVR_SUCCESS;
}

// Installs a service with custom type, startup mode and additional parameters.
int CSvrCtrl::Install(int service_type, int start_mode, const wchar_t* args,
	const wchar_t* szSvrName, const wchar_t* szDisplayName, const wchar_t* szDescription)
{
	//if (m_hSCManager == nullptr)
	//{
	//	std::wcout << L"1. CreateService failed: " << GetLastErrorAsString().c_str() << std::endl;
	//	return SVR_ERR_OPEN_SCMANAGER;
	//}

	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	if (m_hSCManager == nullptr)
	{
		return SVR_ERR_OPEN_SCMANAGER;
	}

	wchar_t szPath[MAX_PATH];

	if (GetModuleFileName(nullptr, &szPath[0], MAX_PATH) == 0)
		return SVR_ERR_GET_MODULE_PATH;

	// Append command‑line arguments if provided.
	if (args)
	{
		if (args[0] != L' ')
			wcscat_s(szPath, L" ");

		wcscat_s(szPath, args);
	}

	SC_HANDLE schService = CreateService(
		m_hSCManager,
		szSvrName,
		szDisplayName,
		SERVICE_ALL_ACCESS,
		service_type,
		start_mode,
		SERVICE_ERROR_NORMAL,
		&szPath[0],
		nullptr,
		nullptr,
		nullptr,
		nullptr,
		nullptr);

	if (schService == nullptr)
	{
		return SVR_ERR_CREATE_SERVICE;
	}

	CloseServiceHandle(schService);

	if (szDescription != nullptr)
		SetServiceDescription(szSvrName, szDescription);

	return SVR_SUCCESS;
}

// Removes a service from the Service Control Manager.
int CSvrCtrl::Remove(const wchar_t* szSvrName)
{
	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	SC_HANDLE schService = OpenService(m_hSCManager, szSvrName, DELETE);

	if (schService == nullptr)
	{
		return SVR_ERR_OPEN_SERVICE;
	}

	// Attempt deletion.
	if (DeleteService(schService) == 0)
	{
		CloseServiceHandle(schService);
		return SVR_ERR_DELETE_SERVICE;
	}

	CloseServiceHandle(schService);
	return SVR_SUCCESS;
}

// Starts a service and waits until it reaches the Running state.
int CSvrCtrl::Start(const wchar_t* szSvrName)
{
	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	SC_HANDLE schService = nullptr;
	SERVICE_STATUS_PROCESS ssStatus = { 0 };
	DWORD dwOldCheckPoint = 0;
	DWORD dwStartTickCount = 0;
	DWORD dwBytesNeeded = 0;

	schService = OpenService(m_hSCManager, szSvrName, SERVICE_ALL_ACCESS);

	if (schService == nullptr)
		return SVR_ERR_OPEN_SERVICE;

	// Initiate start.
	if (StartService(schService, 0, nullptr) == 0)
	{
		CloseServiceHandle(schService);
		return SVR_ERR_START_SERVICE;
	}

	// Query initial status.
	if (!QueryServiceStatusEx(
		schService,
		SC_STATUS_PROCESS_INFO,
		(LPBYTE)&ssStatus,
		sizeof(SERVICE_STATUS_PROCESS),
		&dwBytesNeeded))
	{
		CloseServiceHandle(schService);
		return SVR_ERR_START_TIMEOUT;
	}

	dwStartTickCount = GetTickCount();
	dwOldCheckPoint = ssStatus.dwCheckPoint;

	// Poll the service until start‑pending is cleared.
	while (ssStatus.dwCurrentState == SERVICE_START_PENDING)
	{
		DWORD dwWaitTime = ssStatus.dwWaitHint / 10;

		if (dwWaitTime < 1000)
			dwWaitTime = 1000;
		else if (dwWaitTime > 10000)
			dwWaitTime = 10000;

		Sleep(dwWaitTime);

		// Re‑query status.
		if (!QueryServiceStatusEx(
			schService,
			SC_STATUS_PROCESS_INFO,
			(LPBYTE)&ssStatus,
			sizeof(SERVICE_STATUS_PROCESS),
			&dwBytesNeeded))
			break;

		if (ssStatus.dwCheckPoint > dwOldCheckPoint)
		{
			dwStartTickCount = GetTickCount();
			dwOldCheckPoint = ssStatus.dwCheckPoint;
		}
		else if (GetTickCount() - dwStartTickCount > ssStatus.dwWaitHint)
		{
			break;
		}
	}

	CloseServiceHandle(schService);

	if (ssStatus.dwCurrentState == SERVICE_RUNNING)
		return SVR_STATE_RUNNING;

	return SVR_ERR_START_TIMEOUT;
}

// Issues a STOP control request.
int CSvrCtrl::Stop(const wchar_t* szSvrName)
{
	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	SC_HANDLE schService = OpenService(m_hSCManager, szSvrName, SERVICE_ALL_ACCESS);

	if (schService == nullptr)
		return SVR_ERR_OPEN_SERVICE;

	SERVICE_STATUS ssStatus;

	// Request STOP.
	if (ControlService(schService, SERVICE_CONTROL_STOP, &ssStatus) == 0)
	{
		CloseServiceHandle(schService);
		return SVR_ERR_CONTROL_SERVICE;
	}

	CloseServiceHandle(schService);
	return SVR_SUCCESS;
}

// Issues a PAUSE control request.
int CSvrCtrl::Pause(const wchar_t* szSvrName)
{
	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	SC_HANDLE schService = OpenService(m_hSCManager, szSvrName, SERVICE_ALL_ACCESS);

	if (schService == nullptr)
		return SVR_ERR_OPEN_SERVICE;

	SERVICE_STATUS ssStatus;

	if (ControlService(schService, SERVICE_CONTROL_PAUSE, &ssStatus) == 0)
	{
		CloseServiceHandle(schService);
		return SVR_ERR_CONTROL_SERVICE;
	}

	CloseServiceHandle(schService);
	return SVR_SUCCESS;
}

// Issues a CONTINUE control request.
int CSvrCtrl::Continue(const wchar_t* szSvrName)
{
	int elevation_result = SelfElevate();
	if (elevation_result != 0)
		return elevation_result;

	SC_HANDLE schService = OpenService(m_hSCManager, szSvrName, SERVICE_ALL_ACCESS);

	if (schService == nullptr)
		return SVR_ERR_OPEN_SERVICE;

	SERVICE_STATUS ssStatus;

	if (ControlService(schService, SERVICE_CONTROL_CONTINUE, &ssStatus) == 0)
	{
		CloseServiceHandle(schService);
		return SVR_ERR_CONTROL_SERVICE;
	}

	CloseServiceHandle(schService);
	return SVR_SUCCESS;
}

// Updates the service description safely by locking the SCM database.
bool CSvrCtrl::SetServiceDescription(const wchar_t* szSvrName, const wchar_t* szDescription) noexcept
{
	// Attempt to lock the service database before modifying configuration.
	SC_LOCK sclLock = LockServiceDatabase(m_hSCManager);


	if (sclLock == nullptr)
	{
		// If locking fails for reasons other than the database being busy, abort.
		if (GetLastError() != ERROR_SERVICE_DATABASE_LOCKED)
			return false;


		// Allocate buffer to retrieve lock information.
		LPQUERY_SERVICE_LOCK_STATUS lpqslsBuf = static_cast<LPQUERY_SERVICE_LOCK_STATUS>(
			LocalAlloc(LPTR, sizeof(QUERY_SERVICE_LOCK_STATUS) + 256));


		if (lpqslsBuf == nullptr)
			return false;


		DWORD dwBytesNeeded;
		if (!QueryServiceLockStatus(m_hSCManager, lpqslsBuf,
			sizeof(QUERY_SERVICE_LOCK_STATUS) + 256, &dwBytesNeeded))
		{
			LocalFree(lpqslsBuf);
			return false;
		}


		LocalFree(lpqslsBuf);
	}


	// SCM database locked successfully; safe to proceed with configuration changes.
	bool bRet = true;


	SC_HANDLE schService = OpenService(m_hSCManager, szSvrName, SERVICE_CHANGE_CONFIG);
	if (schService == nullptr)
	{
		UnlockServiceDatabase(sclLock);
		return false;
	}


	SERVICE_DESCRIPTION sdBuf;
	sdBuf.lpDescription = const_cast<wchar_t*>(szDescription);


	// Set the new service description.
	if (!ChangeServiceConfig2(schService, SERVICE_CONFIG_DESCRIPTION, &sdBuf))
		bRet = false;


	UnlockServiceDatabase(sclLock);
	CloseServiceHandle(schService);


	return bRet;
}

// Attempts to relaunch the process with elevated privileges when required (UAC).
int CSvrCtrl::SelfElevate()
{
	// No elevation required on pre-Vista systems.
	if (!IsWindowsVistaOrGreater())
		return 0;


	HANDLE Token = nullptr;
	TOKEN_ELEVATION Elevation = { 0 };
	DWORD ReturnSize = 0;


	// Query elevation state of current process.
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_READ, &Token) ||
		!GetTokenInformation(Token, TokenElevation, &Elevation, sizeof(Elevation), &ReturnSize))
	{
		// If elevation cannot be checked, assume non-elevated but do not treat as fatal.
		return 0;
	}


	// Already elevated → no action needed.
	if (Elevation.TokenIsElevated)
		return 0;


	// Build the executable path.
	wstring FileName(MAX_PATH, 0);
	GetModuleFileName(nullptr, &FileName[0], MAX_PATH);
	FileName.erase(FileName.find_first_of(L'\0'));


	// Retrieve full command line.
	wstring pStrCmdLine = GetCommandLine();


	size_t executable_end_pos = 0;

	if (pStrCmdLine.size() > 0 && pStrCmdLine[0] == L'"')
	{
		// La riga di comando inizia con virgolette (percorso con spazi).
		// Cerchiamo la virgoletta di chiusura.
		executable_end_pos = pStrCmdLine.find(L'"', 1);
		if (executable_end_pos != wstring::npos)
		{
			executable_end_pos++; // Includi la virgoletta di chiusura
		}
		else
		{
			// Caso improbabile, ma se la virgoletta non chiude, assumiamo il percorso finisca dove GetModuleFileName lo farebbe
			executable_end_pos = FileName.size();
		}
	}
	else
	{
		// Nessuna virgoletta iniziale (percorso senza spazi).
		executable_end_pos = FileName.size();
	}

	// Saltiamo gli spazi bianchi successivi al percorso dell'eseguibile.
	size_t start_of_params = pStrCmdLine.find_first_not_of(L' ', executable_end_pos);

	if (start_of_params != wstring::npos)
	{
		// Se troviamo i parametri, tagliamo tutto ciò che precede.
		pStrCmdLine.erase(0, start_of_params);
	}
	else
	{
		// Nessun parametro trovato (solo il percorso o spazi)
		pStrCmdLine.clear();
	}

	SHELLEXECUTEINFO Info = { 0 };
	Info.cbSize = sizeof(Info);
	Info.lpVerb = L"runas";
	Info.lpFile = &FileName[0];
	Info.lpParameters = pStrCmdLine.empty() ? nullptr : &pStrCmdLine[0];
	Info.hwnd = nullptr;
	Info.nShow = SW_HIDE;
	Info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;

	if (!ShellExecuteEx(&Info))
	{
		return SVR_ERR_ELEVATION_FAILED;
	}
	
	if (Info.hProcess == nullptr)
	{
		// Impossibile ottenere l'handle del processo elevato.
		return SVR_ERR_ELEVATION_FAILED;
	}

	// Attendiamo che il processo elevato finisca l'operazione.
	// L'attesa di 10s è un compromesso. Se l'operazione richiede più tempo, avremo un timeout.
	// Per operazioni di servizio, l'attesa dovrebbe essere sufficientemente lunga.
	DWORD dwWait = WaitForSingleObject(Info.hProcess, 30000); // 30 secondi

	DWORD exitCode = 0; 

	if (dwWait == WAIT_OBJECT_0)
	{
		// Il processo elevato è terminato.
		if (GetExitCodeProcess(Info.hProcess, &exitCode))
		{
			// Successo: exitCode ora contiene il risultato di CSvrCtrl del processo figlio (es. 0, -3, 2).
			// Dobbiamo chiudere l'handle prima di ritornare.
			CloseHandle(Info.hProcess);
			
			if (exitCode == 0)
				return SVR_ELEVATION_EXIT;

			return (int)exitCode;
		}
		else
		{
			// Impossibile ottenere il codice di uscita
			CloseHandle(Info.hProcess);
			return SVR_ERR_ELEVATION_FAILED; // -1
		}
	}
	//else if (dwWait == WAIT_TIMEOUT)
	//{
	//	// Timeout: Il processo è ancora running.
	//	// Se non è terminato, non possiamo avere un exit code.
	//	// Possiamo tentare di terminare il processo o semplicemente chiudere l'handle e segnalare fallimento.

	//	// **OPZIONE A: Fallimento/Timeout**
	//	// N.B.: Se l'operazione era START, il processo potrebbe essere rimasto "pending" per più di 10s.
	//	CloseHandle(Info.hProcess);
	//	return SVR_ERR_ELEVATION_FAILED; // -1 (Fallimento nel completare la delega in tempo)
	//}
	//
	//// WAIT_FAILED
	
	// Altro errore di attesa.
	CloseHandle(Info.hProcess);

	return SVR_ERR_ELEVATION_FAILED; // -1
}
#endif
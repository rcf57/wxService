/* Copyright (C) 2016-2020 Thomas Hauck - All Rights Reserved.

   Distributed under MIT license.
   See file LICENSE for detail or copy at https://opensource.org/licenses/MIT

   The author would be happy if changes and
   improvements were reported back to him.

   Author:  Thomas Hauck
   Email:   Thomas@fam-hauck.de
*/

/**
 * @file svrctrl.h
 * @brief Provides a class interface for managing Windows services, including
 *        installation, removal, and control operations.
 */

#ifndef SVRCTRL_H
#define SVRCTRL_H

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>

 /**
  * @class CSvrCtrl
  * @brief Exports commands for managing and controlling Windows service operations.
  *
  * This class provides methods to install, remove, start, stop, pause, and resume
  * Windows services. It also offers internal helper functions for privilege
  * elevation and setting service descriptions.
  */
class CSvrCtrl
{
public:
	/**
	 * @brief Constructs a CSvrCtrl object.
	 *
	 * Initializes the internal Service Control Manager (SCM) handle.
	 */
	CSvrCtrl(void) noexcept;

	/**
	 * @brief Destroys the CSvrCtrl object.
	 *
	 * Ensures any allocated SCM resources are properly released.
	 */
	~CSvrCtrl(void);

	/// Deleted copy constructor.
	CSvrCtrl(const CSvrCtrl&) = delete;
	/// Deleted move constructor.
	CSvrCtrl(CSvrCtrl&&) = delete;
	/// Deleted copy assignment operator.
	CSvrCtrl& operator=(const CSvrCtrl&) = delete;
	/// Deleted move assignment operator.
	CSvrCtrl& operator=(CSvrCtrl&&) = delete;

	/**
	 * @brief Installs a Windows service.
	 *
	 * @param szSvrName      The internal service name.
	 * @param szDisplayName  The display name shown in Windows service manager.
	 * @param szDescription  Optional service description.
	 * @return A status code (0 on success, non‑zero on failure).
	 */
	int Install(const wchar_t* szSvrName, const wchar_t* szDisplayName, const wchar_t* szDescription = nullptr);

	/**
	 * @brief Installs a Windows service with extended parameters.
	 *
	 * @param service_type   The service type (e.g., SERVICE_WIN32_OWN_PROCESS).
	 * @param start_mode     The startup type (e.g., SERVICE_AUTO_START).
	 * @param args            Optional command‑line arguments.
	 * @param szSvrName      The internal service name.
	 * @param szDisplayName  The display name shown in Windows service manager.
	 * @param szDescription  Optional service description.
	 * @return A status code (0 on success, non‑zero on failure).
	 */
	int Install(int service_type, int start_mode, const wchar_t* args, const wchar_t* szSvrName, const wchar_t* szDisplayName, const wchar_t* szDescription = nullptr);

	/**
	 * @brief Removes a Windows service.
	 *
	 * @param szSvrName The internal service name.
	 * @return A status code (0 on success, non‑zero on failure).
	 */
	int Remove(const wchar_t* szSvrName);

	/**
	 * @brief Starts a Windows service.
	 *
	 * @param szSvrName The internal service name.
	 * @return A status code indicating success or failure.
	 */
	int Start(const wchar_t* szSvrName);

	/**
	 * @brief Stops a Windows service.
	 *
	 * @param szSvrName The internal service name.
	 * @return A status code indicating success or failure.
	 */
	int Stop(const wchar_t* szSvrName);

	/**
	 * @brief Pauses a running Windows service.
	 *
	 * @param szSvrName The internal service name.
	 * @return A status code indicating success or failure.
	 */
	int Pause(const wchar_t* szSvrName);

	/**
	 * @brief Resumes a paused Windows service.
	 *
	 * @param szSvrName The internal service name.
	 * @return A status code indicating success or failure.
	 */
	int Continue(const wchar_t* szSvrName);

private:
	/**
	 * @brief Elevates the process privileges to administrator level.
	 *
	 * This is required for operations that modify system service configuration.
	 *
	 * @return A status code indicating success or failure.
	 */
	int SelfElevate();

	/**
	 * @brief Sets or updates the description of an existing Windows service.
	 *
	 * @param szSvrName     The internal service name.
	 * @param szDescription The service description text.
	 * @return true if the description was updated successfully, false otherwise.
	 */
	bool SetServiceDescription(const wchar_t* szSvrName, const wchar_t* szDescription) noexcept;

private:
	SC_HANDLE m_hSCManager; ///< Handle to the Service Control Manager.
};
#endif

#endif // SVRCTRL_H

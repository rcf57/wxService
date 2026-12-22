
/**
 * @file service.h
 * @brief Defines the service parameter structure and service control functions
 *        used to manage the execution of a service application.
 */

#ifndef SERVICE_H
#define SERVICE_H

#include <functional>
#include <atomic>
#include <string>

 /**
  * @struct SrvParam
  * @brief Holds configuration parameters and callback functions for a service.
  *
  * This structure defines all the information required to initialize and run a
  * service. It allows specifying the service name and optional Windows-specific
  * display information, as well as providing function callbacks for handling
  * service start, stop, and signal events.
  */
typedef struct
{
#if defined(_WIN32) || defined(_WIN64)
	/**
	 * @brief Display name of the service (Windows only).
	 *
	 * This is the human-readable name shown in the Windows Service Manager.
	 */
	std::wstring szDspName;

	/**
	 * @brief Description text of the service (Windows only).
	 *
	 * Used to provide a longer explanation of the service in Windows systems.
	 */
	std::wstring szDescribe;
#endif

	/**
	 * @brief Internal name of the service.
	 *
	 * This is the unique identifier used by the service manager system.
	 */
	std::wstring szSrvName;

	/**
	 * @brief Callback executed when the service is starting.
	 *
	 * @return An integer status code. Returning a non-zero value indicates that
	 *         service startup has failed.
	 */
	std::function<int()> fnStartCallBack;

	/**
	 * @brief Callback executed when the service receives a stop request.
	 */
	std::function<void()> fnStopCallBack;

	/**
	 * @brief Callback executed when the service receives a custom signal or control code.
	 */
	std::function<void()> fnSignalCallBack;

#if defined(_WIN32) || defined(_WIN64)

	/**
	 * @brief Callback executed when the service receives a PAUSE request.
	 *
	 * @return 0 on success, non-zero on failure to transition state.
	 */
	std::function<int()> fnPauseCallBack; 

	/**
	 * @brief Callback executed when the service receives a CONTINUE request.
	 *
	 * @return 0 on success, non-zero on failure to transition state.
	 */
	std::function<int()> fnContinueCallBack;
	
#endif

	/**
	 * @brief Console execution callback.
	 *
	 * This callback is used when the application is running in console mode.
	 * It manages console interaction and must not return until the application
	 * is terminating.
	 *
	 * The callback receives pointers to two boolean flags representing the
	 * execution state of the main application logic.
	 *
	 * @param pIsStarted
	 *        Pointer to a flag that becomes true once the main application
	 *        has successfully started.
	 *
	 * @param pIsStopped
	 *        Pointer to a flag that becomes true when the application is
	 *        stopping or has been requested to terminate.
	 *
	 * @note The callback is expected to block (e.g. by looping and sleeping)
	 *       and periodically poll the flags until termination.
	 */
	std::function<void(const std::atomic<bool>* pIsStarted, const std::atomic<bool>* pIsStopped)> fnConsoleCallBack;

} SrvParam;

/**
 * @brief Entry point for the service application's main logic.
 *
 * This function handles service initialization, registers callbacks, and starts
 * the service control loop that responds to system events.
 *
 * @param argc    The argument count from the command line.
 * @param argv    The argument vector from the command line.
 * @param SvPara  The service parameter block defining service properties and callbacks.
 * @return An integer status code indicating success or failure.
 */
int ServiceMain(int argc, const char* argv[], const SrvParam& SvPara);

/**
 * @brief Forces the service to abort its execution.
 *
 * This function can be called when a fatal error occurs during service
 * operation and a clean shutdown is not possible.
 */
void ServiceAbort();

#endif // SERVICE_H

/**
 * @file srvresult.h
 * @brief Defines the SrvResult enumeration used to represent service operation results.
 */

#pragma once

/**
 * @enum SrvResult
 * @brief Enumerates result codes returned by service management operations.
 *
 * This enumeration defines both success states and error conditions that may occur
 * during service installation, control, or privilege elevation. Positive values
 * indicate non-error status notifications, zero indicates success, and negative
 * values represent failure conditions.
 */
enum SrvResult
{
    SVR_SUCCESS = 0,               /**< Operation completed successfully. */
    SVR_ELEVATION_EXIT = 1,        /**<
                                     * Indicates that the process has relaunched itself
                                     * with elevated (administrator) privileges and must exit
                                     * the current execution context.
                                     */
    SVR_STATE_RUNNING = 2,         /**<
                                     * Status code used only during service start:
                                     * The service is now running.
                                     */
    SVR_ERR_ELEVATION_FAILED = -1, /**< Elevation to administrator privileges failed. */
    SVR_ERR_GET_MODULE_PATH = -2,  /**< Failure retrieving module path via GetModuleFileName. */
    SVR_ERR_CREATE_SERVICE = -3,   /**< Failure creating the service via CreateService. */
    SVR_ERR_OPEN_SERVICE = -4,     /**< Failure opening the service (not found or access denied). */
    SVR_ERR_DELETE_SERVICE = -5,   /**< Failure deleting the service. */
    SVR_ERR_START_SERVICE = -6,    /**< Failure calling StartService. */
    SVR_ERR_CONTROL_SERVICE = -7,  /**< Failure calling ControlService (Stop / Pause / Continue). */
    SVR_ERR_START_TIMEOUT = -8,    /**< Service failed to reach the Running state within timeout. */
	SVR_ERR_OPEN_SCMANAGER = -9    /**< Failure opening the Service Control Manager (SCM). */
};

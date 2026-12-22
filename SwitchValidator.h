/**
 * @file SwitchValidator.h
 * @brief Command-line switch validation and execution ordering.
 *
 * Ensures mutually exclusive service options are rejected and sorts valid
 * commands into the required execution order (e.g., install before start).
 *
 * @author Claudio Fabiano Rossato
 * @copyright (c) 2019-2026 Claudio Fabiano Rossato
 */

#pragma once

#include <wx/cmdline.h>
#include <vector>

// Recognized service and application command types.
enum class CmdType
{
	INSTALL,    // Install the Windows service
	REMOVE,     // Uninstall the Windows service
	AUTOSTART,  // Configure the Windows service to start automatically at boot
	START,      // Start the installed service
	STOP,       // Stop the running service
	PAUSE,      // Pause the running service
	RESUME,     // Resume a paused service
	RELOAD,     // Reload service configuration (reserved for future use)
	CONSOLE     // Run interactively in foreground console mode
};

// Outcome of command-line validation.
struct CmdValidationResult
{
	bool ok = true;                 // False if conflicting or missing switches were detected
	wxString error;                 // Human-readable description of the validation error
	std::vector<CmdType> ordered;   // Commands sorted in the exact order they must execute
};

/**
 * Validates command-line switches for conflicts and returns them in execution order.
 *
 * On Windows, multiple compatible flags can be combined in a single invocation
 * (e.g. `-i -a` to install with autostart, or `-x -r` to stop and remove).
 * On Linux, only console mode (`-t`) is handled here because systemd / init.d
 * manage the daemon lifecycle externally.
 *
 * @param parser Parsed wxCmdLineParser instance.
 * @param supportPauseAndContinue Enable validation for pause (-p) and resume (-u).
 */
CmdValidationResult ValidateAndOrderCommands(const wxCmdLineParser& parser,
                                             bool supportPauseAndContinue = true);
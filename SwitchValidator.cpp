/**
 * @file SwitchValidator.cpp
 * @brief Command-line switch conflict checks and execution ordering.
 *
 * @author Claudio Fabiano Rossato
 * @copyright (c) 2019-2026 Claudio Fabiano Rossato
 */

#include "SwitchValidator.h"

CmdValidationResult ValidateAndOrderCommands(const wxCmdLineParser& parser,
                                             bool supportPauseAndContinue)
{
    CmdValidationResult result;

    bool has_t = parser.Found("t");

#if defined(_WIN32) || defined(_WIN64)

    bool has_i = parser.Found("i");
    bool has_r = parser.Found("r");
    bool has_a = parser.Found("a");
    bool has_s = parser.Found("s");
    bool has_x = parser.Found("x");
    bool has_p = supportPauseAndContinue && parser.Found("p");
    bool has_u = supportPauseAndContinue && parser.Found("u");

    bool hasServiceCmd = has_i || has_r || has_a || has_s || has_x || has_p || has_u;

    // Console mode (-t) cannot be combined with Windows SCM control switches.
    if (hasServiceCmd && has_t)
    {
        result.ok = false;
        result.error = "Console mode (-t) cannot be combined with service control commands ";
        result.error << (supportPauseAndContinue ? "(-i,-r,-a,-s,-x,-p,-u)." : "(-i,-r,-a,-s,-x).");
        return result;
    }

    // Install (-i) can only be combined with autostart (-a).
    if (has_i && (has_r || has_s || has_x || has_p || has_u))
    {
        result.ok = false;
        result.error = supportPauseAndContinue
            ? "Install (-i) cannot be combined with remove, start, stop, pause, or resume commands."
            : "Install (-i) cannot be combined with remove, start or stop commands.";
        return result;
    }

    // Remove (-r) cannot be combined with autostart (-a) or start (-s).
    if (has_r && (has_a || has_s))
    {
        result.ok = false;
        result.error = "Remove (-r) cannot be combined with autostart (-a) or start (-s).";
        return result;
    }

    // Stop (-x) cannot be combined with autostart (-a) or start (-s).
    if (has_x && (has_a || has_s))
    {
        result.ok = false;
        result.error = "Stop (-x) cannot be combined with autostart (-a) or start (-s).";
        return result;
    }

    // Pause (-p) and resume (-u) can only be used alone or together.
    if ((has_p || has_u) && (has_r || has_a || has_s || has_x))
    {
        result.ok = false;
        result.error = "Pause (-p) or resume (-u) cannot be combined with remove (-r), autostart (-a), start (-s), or stop (-x).";
        return result;
    }

    if (has_t)
    {
        result.ordered.push_back(CmdType::CONSOLE);
        return result;
    }

    // Build commands in the exact sequence expected by the service controller:
    // Install -> Autostart -> Start -> Pause -> Resume -> Stop -> Remove
    if (has_i) result.ordered.push_back(CmdType::INSTALL);
    if (has_a) result.ordered.push_back(CmdType::AUTOSTART);
    if (has_s) result.ordered.push_back(CmdType::START);
    if (has_p) result.ordered.push_back(CmdType::PAUSE);
    if (has_u) result.ordered.push_back(CmdType::RESUME);
    if (has_x) result.ordered.push_back(CmdType::STOP);
    if (has_r) result.ordered.push_back(CmdType::REMOVE);

    // On Windows, running the executable directly with no switches is only valid
    // when started by the Service Control Manager (which passes no CLI flags),
    // unless invoked manually without options—require an explicit switch here.
    if (result.ordered.empty())
    {
        result.ok = false;
        result.error = supportPauseAndContinue
            ? "No action command specified. At least one switch is required to define the operation mode: "
              "either a service control command (-i, -r, -a, -s, -x, -p, -u) or console mode (-t)."
            : "No action command specified. At least one switch is required to define the operation mode: "
              "either a service control command (-i, -r, -a, -s, -x) or console mode (-t).";
    }
#else
    if (has_t)
    {
        result.ordered.push_back(CmdType::CONSOLE);
        return result;
    }
#endif

    return result;
}
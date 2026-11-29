// src/policy/policies.cpp — YOU IMPLEMENT. Spec §5.2.

#include "policy/policies.h"

#include <utility>

AllowlistPolicy::AllowlistPolicy(const std::vector<std::string>& programs) : programs_(programs.begin(), programs.end()) {
}

Decision AllowlistPolicy::evaluate(const CommandRequest& req) {
    if (programs_.count(req.program) == 1)
    {
        return Decision::allow(req.program + " is on the allowlist", name());
    }

    return Decision::deny(req.program + " is not on the allowlist", name());
}

ArgumentPatternPolicy::ArgumentPatternPolicy(std::vector<std::string> patterns)
    : patterns_(std::move(patterns)) {}

Decision ArgumentPatternPolicy::evaluate(const CommandRequest& req) {
    const std::string line = req.command_line();

    for (const std::string& pattern : patterns_)
    {
        if (!pattern.empty() && line.find(pattern) != std::string::npos)
        {
            return Decision::deny("Command contains a blocked pattern", name());
        }
    }

    return Decision::allow("No blocked patterns found", name());
}

ConfirmPolicy::ConfirmPolicy(const std::vector<std::string>& programs) : programs_(programs.begin(), programs.end()) {
}

Decision ConfirmPolicy::evaluate(const CommandRequest& req) {
    if (programs_.count(req.program) == 1)
    {
        return Decision::ask(req.program + " requires confirmation", name());
    }

    return Decision::allow("No confirmation required", name());
}

RateLimitPolicy::RateLimitPolicy(std::size_t max_commands, double window_seconds, const Clock& clock)
    : max_(max_commands), window_(window_seconds), clock_(clock) {}

Decision RateLimitPolicy::evaluate(const CommandRequest& req) {
    (void)req;

    const double now = clock_.now_seconds();

    if (!times_.empty())
    {
        while (now - times_.front() >= window_)
        {
            times_.pop();
            if (times_.empty())
                break;
        }
    }   

    if (times_.size() >= max_)
    {
        return Decision::deny("Command rate limit reached", name());
    }

    times_.push(now);
    return Decision::allow("Command is within the rate limit", name());
}

std::size_t RateLimitPolicy::tracked() const noexcept { return times_.size(); }

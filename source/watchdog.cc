#include "watchdog.h"
#include <thread>

Watchdog::Watchdog(double timeout_seconds) : timeout_seconds(timeout_seconds), running(false) {
}

Watchdog::~Watchdog() {
    stop(); 
}

void Watchdog::registerComponent(const std::string& component_id, std::function<void()> action_on_timeout) {
    std::lock_guard<std::mutex> lock(mutex);
    last_heartbeats[component_id] = std::chrono::steady_clock::now();
    timeout_actions[component_id] = action_on_timeout;
    Logger::info("Watchdog: Registered component " + component_id);
}

void Watchdog::heartbeat(const std::string& component_id) {
    std::lock_guard<std::mutex> lock(mutex);
    if (last_heartbeats.find(component_id) != last_heartbeats.end()) {
        last_heartbeats[component_id] = std::chrono::steady_clock::now();
    }
}

void Watchdog::start() {
    if (!running.exchange(true)) {
        monitor_thread = std::thread(&Watchdog::monitorLoop, this);
        Logger::info("Watchdog: Started monitoring with timeout " + std::to_string(timeout_seconds) + "s");
    }
}

void Watchdog::stop() {
    if (running.exchange(false)) {
        if (monitor_thread.joinable()) {
            monitor_thread.join();
        }
        Logger::info("Watchdog: Stopped monitoring");
    }
}

void Watchdog::monitorLoop() {
    while (running) {
        // Check every half timeout period
        std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(timeout_seconds * 500)));
        
        std::lock_guard<std::mutex> lock(mutex);
        auto now = std::chrono::steady_clock::now();
        
        for (const auto& [component_id, last_heartbeat] : last_heartbeats) {
            auto elapsed = std::chrono::duration_cast<std::chrono::duration<double>>(now - last_heartbeat).count();
            
            if (elapsed > timeout_seconds) {
                Logger::error("Watchdog timeout for " + component_id + "! Elapsed: " + 
                             std::to_string(elapsed) + "s. Executing action...");
                
                if (timeout_actions.find(component_id) != timeout_actions.end()) {
                    try {
                        timeout_actions[component_id]();
                    } catch (const std::exception& e) {
                        Logger::error("Watchdog action failed for " + component_id + ": " + e.what());
                    }
                }
                
                // Reset heartbeat to avoid repeated timeouts
                last_heartbeats[component_id] = now;
            }
        }
    }
    Logger::info("Watchdog: Monitor loop exited");
}

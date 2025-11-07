#ifndef WATCHDOG_H
#define WATCHDOG_H

#include <chrono>
#include <mutex>
#include <functional>
#include <unordered_map>
#include <thread>
#include <atomic>
#include "logger.h"

#define WATCHDOG_TIMEOUT 5.0

class Watchdog {
public:
    Watchdog(double timeout_seconds);
    ~Watchdog();
    void registerComponent(const std::string& component_id, std::function<void()> action_on_timeout);
    void heartbeat(const std::string& component_id);
    void start();
    void stop();

private:
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> last_heartbeats;
    std::unordered_map<std::string, std::function<void()>> timeout_actions;
    std::mutex mutex;
    std::atomic<bool> running;
    double timeout_seconds;
    std::thread monitor_thread;

    void monitorLoop();
};

#endif
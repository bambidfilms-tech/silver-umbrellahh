#pragma once

#include <android/log.h>
#include <arpa/inet.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

struct LanPlayer {
    uint32_t id;
    float x, y, z, yaw;
    uint8_t mode;
};

struct LanVoiceFrame {
    uint32_t playerId;
    uint16_t count;
    int16_t samples[480];
};

class LanClient {
    struct SeenPlayer {
        LanPlayer player;
        float seenAt;
    };

    int fd = -1;
    bool connected = false;
    uint32_t id = 0;
    sockaddr_in server{};
    std::mutex serverMutex;
    float lastDiscovery = -2.f;
    float lastServerSeen = -100.f;
    float lastPose = -1.f;
    uint16_t voiceSequence = 0;
    std::atomic<uint8_t> mode{0};
    std::unordered_map<uint32_t, SeenPlayer> players;
    std::array<LanVoiceFrame, 32> voiceQueue{};
    std::atomic<uint32_t> voiceWrite{0};
    std::atomic<uint32_t> voiceRead{0};

    void sendDiscovery(float now) {
        sockaddr_in target{};
        target.sin_family = AF_INET;
        target.sin_port = htons(2456);
        target.sin_addr.s_addr = htonl(INADDR_BROADCAST);
        const uint8_t packet[5] = {'K', 'W', 'M', '1', 1};
        if (sendto(fd, packet, sizeof(packet), 0,
                   reinterpret_cast<sockaddr*>(&target), sizeof(target)) < 0) {
            __android_log_print(ANDROID_LOG_WARN, "manor", "LAN discovery send failed: %d", errno);
        }
        lastDiscovery = now;
    }

public:
    bool start() {
        fd = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd < 0) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "LAN socket creation failed: %d", errno);
            return false;
        }
        int enabled = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) < 0 ||
            fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK) < 0) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "LAN socket setup failed: %d", errno);
            close(fd);
            fd = -1;
            return false;
        }
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_port = 0;
        local.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(fd, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "LAN socket bind failed: %d", errno);
            close(fd);
            fd = -1;
            return false;
        }
        return true;
    }

    void tick(float now, float x, float y, float z, float yaw, bool active,
              uint8_t roomMode) {
        if (fd < 0) return;
        if (mode.exchange(roomMode, std::memory_order_relaxed) != roomMode) {
            players.clear();
        }
        if (now - lastDiscovery >= (connected ? 2.f : 1.f)) sendDiscovery(now);

        uint8_t packet[1024];
        sockaddr_in from{};
        socklen_t fromSize = sizeof(from);
        for (;;) {
            ssize_t size = recvfrom(fd, packet, sizeof(packet), 0,
                                    reinterpret_cast<sockaddr*>(&from), &fromSize);
            if (size < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    __android_log_print(ANDROID_LOG_WARN, "manor", "LAN receive failed: %d", errno);
                }
                break;
            }
            if (size < 5 || std::memcmp(packet, "KWM1", 4) != 0) continue;
            if (packet[4] == 2 && size == 9) {
                uint32_t nextId;
                std::memcpy(&nextId, packet + 5, sizeof(nextId));
                if (connected && (nextId != id ||
                    server.sin_addr.s_addr != from.sin_addr.s_addr ||
                    server.sin_port != from.sin_port)) {
                    players.clear();
                }
                std::lock_guard<std::mutex> lock(serverMutex);
                id = nextId;
                server = from;
                connected = true;
                lastServerSeen = now;
                __android_log_print(ANDROID_LOG_INFO, "manor", "Joined LAN room as player %u", id);
            } else if (packet[4] == 3 && size == 26) {
                lastServerSeen = now;
                LanPlayer player{};
                std::memcpy(&player.id, packet + 5, sizeof(player.id));
                std::memcpy(&player.x, packet + 9, sizeof(float) * 4);
                player.mode = packet[25];
                if (player.id != id && player.mode == mode.load(std::memory_order_relaxed)) {
                    players[player.id] = {player, now};
                } else {
                    players.erase(player.id);
                }
            } else if (packet[4] == 4 && size == 9) {
                lastServerSeen = now;
                uint32_t gone;
                std::memcpy(&gone, packet + 5, sizeof(gone));
                players.erase(gone);
            } else if (packet[4] == 5 && size == 13 + 480 * sizeof(int16_t) &&
                       mode.load(std::memory_order_relaxed)) {
                lastServerSeen = now;
                uint16_t count;
                std::memcpy(&count, packet + 11, sizeof(count));
                if (count != 480) {
                    fromSize = sizeof(from);
                    continue;
                }
                uint32_t write = voiceWrite.load(std::memory_order_relaxed);
                uint32_t read = voiceRead.load(std::memory_order_acquire);
                if (write - read < voiceQueue.size()) {
                    LanVoiceFrame& frame = voiceQueue[write % voiceQueue.size()];
                    std::memcpy(&frame.playerId, packet + 5, sizeof(frame.playerId));
                    std::memcpy(&frame.count, packet + 11, sizeof(frame.count));
                    std::memcpy(frame.samples, packet + 13, sizeof(frame.samples));
                    voiceWrite.store(write + 1, std::memory_order_release);
                }
            }
            fromSize = sizeof(from);
        }

        if (connected && now - lastServerSeen > 6.f) {
            std::lock_guard<std::mutex> lock(serverMutex);
            connected = false;
            players.clear();
        }

        if (connected && active && now - lastPose >= .05f) {
            uint8_t pose[26] = {'K', 'W', 'M', '1', 3};
            const float values[4] = {x, y, z, yaw};
            std::memcpy(pose + 5, &id, sizeof(id));
            std::memcpy(pose + 9, values, sizeof(values));
            pose[25] = mode.load(std::memory_order_relaxed);
            std::lock_guard<std::mutex> lock(serverMutex);
            if (sendto(fd, pose, sizeof(pose), 0,
                       reinterpret_cast<sockaddr*>(&server), sizeof(server)) < 0) {
                __android_log_print(ANDROID_LOG_WARN, "manor", "LAN pose send failed: %d", errno);
            }
            lastPose = now;
        }

        for (auto it = players.begin(); it != players.end();) {
            if (now - it->second.seenAt > 3.f) it = players.erase(it);
            else ++it;
        }
    }

    void sendVoice(const int16_t* samples) {
        if (fd < 0 || !mode.load(std::memory_order_relaxed)) return;
        uint8_t packet[13 + 480 * sizeof(int16_t)] = {'K', 'W', 'M', '1', 5};
        std::memcpy(packet + 9, &voiceSequence, sizeof(voiceSequence));
        const uint16_t count = 480;
        std::memcpy(packet + 11, &count, sizeof(count));
        std::memcpy(packet + 13, samples, 480 * sizeof(int16_t));
        std::lock_guard<std::mutex> lock(serverMutex);
        if (!connected) return;
        std::memcpy(packet + 5, &id, sizeof(id));
        if (sendto(fd, packet, sizeof(packet), 0,
                   reinterpret_cast<sockaddr*>(&server), sizeof(server)) < 0) {
            __android_log_print(ANDROID_LOG_WARN, "manor", "LAN voice send failed: %d", errno);
        }
        ++voiceSequence;
    }

    bool receiveVoice(LanVoiceFrame* frame) {
        uint32_t read = voiceRead.load(std::memory_order_relaxed);
        if (read == voiceWrite.load(std::memory_order_acquire)) return false;
        *frame = voiceQueue[read % voiceQueue.size()];
        voiceRead.store(read + 1, std::memory_order_release);
        return true;
    }

    bool isConnected() {
        std::lock_guard<std::mutex> lock(serverMutex);
        return connected;
    }

    void discardVoice() {
        voiceRead.store(voiceWrite.load(std::memory_order_acquire), std::memory_order_release);
    }

    std::vector<LanPlayer> peers() const {
        std::vector<LanPlayer> result;
        result.reserve(players.size());
        for (const auto& entry : players) result.push_back(entry.second.player);
        return result;
    }

    ~LanClient() {
        if (fd >= 0) close(fd);
    }
};

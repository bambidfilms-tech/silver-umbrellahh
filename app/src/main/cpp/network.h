#pragma once

#include <android/log.h>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

struct LanPlayer {
    uint32_t id;
    float x, y, z, yaw;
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
    float lastDiscovery = -2.f;
    float lastPose = -1.f;
    std::unordered_map<uint32_t, SeenPlayer> players;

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

    void tick(float now, float x, float y, float z, float yaw, bool active) {
        if (fd < 0) return;
        if (!connected || now - lastDiscovery >= 2.f) sendDiscovery(now);

        uint8_t packet[64];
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
                id = nextId;
                server = from;
                connected = true;
                __android_log_print(ANDROID_LOG_INFO, "manor", "Joined LAN room as player %u", id);
            } else if (packet[4] == 3 && size == 25) {
                LanPlayer player{};
                std::memcpy(&player.id, packet + 5, sizeof(player.id));
                std::memcpy(&player.x, packet + 9, sizeof(float) * 4);
                if (player.id != id) players[player.id] = {player, now};
            } else if (packet[4] == 4 && size == 9) {
                uint32_t gone;
                std::memcpy(&gone, packet + 5, sizeof(gone));
                players.erase(gone);
            }
            fromSize = sizeof(from);
        }

        if (connected && active && now - lastPose >= .05f) {
            uint8_t pose[25] = {'K', 'W', 'M', '1', 3};
            const float values[4] = {x, y, z, yaw};
            std::memcpy(pose + 5, &id, sizeof(id));
            std::memcpy(pose + 9, values, sizeof(values));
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

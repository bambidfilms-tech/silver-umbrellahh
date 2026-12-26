#!/usr/bin/env python3
"""LAN room relay for Kawaii Manor headsets (UDP port 2456)."""

import socket
import struct
import time
import math

MAGIC = b"KWM1"
PORT = 2456
MAX_PLAYERS = 8
TIMEOUT = 8.0
HELLO = struct.Struct("<4sB")
WELCOME = struct.Struct("<4sBI")
POSE = struct.Struct("<4sBIffffB")
LEAVE = struct.Struct("<4sBI")
VOICE = struct.Struct("<4sBIHH")
VOICE_SAMPLES = 480
VOICE_PACKET_SIZE = VOICE.size + VOICE_SAMPLES * 2


def run():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("0.0.0.0", PORT))
    sock.settimeout(0.5)
    clients = {}
    by_address = {}
    next_id = 1
    print(f"Kawaii Manor LAN room listening on UDP {PORT}", flush=True)

    try:
        while True:
            now = time.monotonic()
            for player_id, client in list(clients.items()):
                if now - client["seen"] > TIMEOUT:
                    for other_id, other in clients.items():
                        if other_id != player_id and other["mode"] == client["mode"]:
                            sock.sendto(LEAVE.pack(MAGIC, 4, player_id), other["address"])
                    by_address.pop(client["address"], None)
                    del clients[player_id]
                    print(f"Player {player_id} timed out", flush=True)

            try:
                data, address = sock.recvfrom(1024)
            except socket.timeout:
                continue
            if len(data) < 5 or data[:4] != MAGIC:
                continue

            if data[4] == 1 and len(data) == HELLO.size:
                player_id = by_address.get(address)
                if player_id is None:
                    if len(clients) >= MAX_PLAYERS:
                        continue
                    player_id = next_id
                    next_id += 1
                    by_address[address] = player_id
                    clients[player_id] = {
                        "address": address, "seen": now, "pose": None, "mode": 0
                    }
                    print(f"Player {player_id} joined from {address[0]}", flush=True)
                clients[player_id]["seen"] = now
                sock.sendto(WELCOME.pack(MAGIC, 2, player_id), address)
                for other_id, other in clients.items():
                    if (other_id != player_id and other["mode"] == clients[player_id]["mode"]
                            and other["pose"] is not None):
                        sock.sendto(other["pose"], address)

            elif data[4] == 3 and len(data) == POSE.size:
                _, _, player_id, x, y, z, yaw, mode = POSE.unpack(data)
                client = clients.get(player_id)
                if (client is None or client["address"] != address or mode not in (0, 1)
                        or not all(map(math.isfinite, (x, y, z, yaw)))):
                    continue
                client["seen"] = now
                if mode != client["mode"]:
                    for other_id, other in clients.items():
                        if other_id != player_id and other["mode"] == client["mode"]:
                            sock.sendto(LEAVE.pack(MAGIC, 4, player_id), other["address"])
                client["mode"] = mode
                forwarded = POSE.pack(MAGIC, 3, player_id, x, y, z, yaw, mode)
                client["pose"] = forwarded
                for other_id, other in clients.items():
                    if other_id != player_id and other["mode"] == mode:
                        sock.sendto(forwarded, other["address"])

            elif data[4] == 5 and len(data) == VOICE_PACKET_SIZE:
                _, _, player_id, _sequence, count = VOICE.unpack_from(data)
                client = clients.get(player_id)
                if (client is None or client["address"] != address or client["mode"] != 1
                        or count != VOICE_SAMPLES):
                    continue
                client["seen"] = now
                for other_id, other in clients.items():
                    if other_id != player_id and other["mode"] == 1:
                        sock.sendto(data, other["address"])
    except KeyboardInterrupt:
        print("\nStopping LAN room", flush=True)
    finally:
        sock.close()


if __name__ == "__main__":
    run()

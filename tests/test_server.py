import select
import socket
import struct
import subprocess
import sys
import time
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MAGIC = b"KWM1"
HELLO = struct.Struct("<4sB")
WELCOME = struct.Struct("<4sBI")
POSE = struct.Struct("<4sBIffffB")
VOICE = struct.Struct("<4sBIHH")
VOICE_SAMPLES = 480


class LanServerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = subprocess.Popen(
            [sys.executable, "server.py"],
            cwd=ROOT,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cls.clients = []

    @classmethod
    def tearDownClass(cls):
        for client, _ in cls.clients:
            client.close()
        cls.server.send_signal(2)
        try:
            cls.server.wait(timeout=3)
        except subprocess.TimeoutExpired:
            cls.server.terminate()
            cls.server.wait(timeout=3)
        if cls.server.returncode not in (0, -2):
            error = cls.server.stderr.read().decode()
            raise AssertionError(f"LAN server exited unexpectedly: {error}")

    def connect_client(self):
        client = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        client.setblocking(False)
        client.bind(("127.0.0.1", 0))
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            client.sendto(HELLO.pack(MAGIC, 1), ("127.0.0.1", 2456))
            readable, _, _ = select.select([client], [], [], 0.2)
            if readable:
                packet, _ = client.recvfrom(1200)
                if len(packet) == WELCOME.size and packet[:5] == MAGIC + b"\x02":
                    player_id = WELCOME.unpack(packet)[2]
                    self.clients.append((client, player_id))
                    return client, player_id
        client.close()
        self.fail("LAN server did not answer discovery")

    def receive(self, client, predicate, timeout=2):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            readable, _, _ = select.select([client], [], [], deadline - time.monotonic())
            if not readable:
                break
            packet, _ = client.recvfrom(1200)
            if predicate(packet):
                return packet
        return None

    def test_casual_room_relays_players_and_voice_separately(self):
        hunt, hunt_id = self.connect_client()
        room_a, room_a_id = self.connect_client()
        room_b, room_b_id = self.connect_client()

        hunt.sendto(POSE.pack(MAGIC, 3, hunt_id, 0, 1.65, 0, 0, 0), ("127.0.0.1", 2456))
        room_a.sendto(POSE.pack(MAGIC, 3, room_a_id, 1, 1.65, 1, 0, 1), ("127.0.0.1", 2456))
        room_b.sendto(POSE.pack(MAGIC, 3, room_b_id, 2, 1.65, 2, 0, 1), ("127.0.0.1", 2456))

        peer_pose = self.receive(
            room_a,
            lambda packet: len(packet) == POSE.size
            and POSE.unpack(packet)[2] == room_b_id
            and POSE.unpack(packet)[-1] == 1,
        )
        self.assertIsNotNone(peer_pose, "casual-room players should see each other")
        self.assertIsNone(
            self.receive(
                hunt,
                lambda packet: len(packet) == POSE.size
                and POSE.unpack(packet)[2] in (room_a_id, room_b_id),
                timeout=0.2,
            ),
            "casual-room positions must not leak into the hunt room",
        )

        voice_payload = bytes((index % 251 for index in range(VOICE_SAMPLES * 2)))
        voice_packet = VOICE.pack(MAGIC, 5, room_a_id, 1, VOICE_SAMPLES) + voice_payload
        room_a.sendto(voice_packet, ("127.0.0.1", 2456))
        relayed_voice = self.receive(room_b, lambda packet: packet[:5] == MAGIC + b"\x05")
        self.assertEqual(relayed_voice, voice_packet, "casual-room voice should be relayed intact")

        hunt_voice = VOICE.pack(MAGIC, 5, hunt_id, 2, VOICE_SAMPLES) + voice_payload
        hunt.sendto(hunt_voice, ("127.0.0.1", 2456))
        self.assertIsNone(
            self.receive(room_a, lambda packet: packet[:5] == MAGIC + b"\x05", timeout=0.2),
            "voice from the hunt room must not reach casual players",
        )


if __name__ == "__main__":
    unittest.main()

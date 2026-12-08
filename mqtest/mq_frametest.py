"""Run against a local MiniMQ broker to check its existing Protobuf wire format."""
import socket
import struct
import unittest
import zlib


def frame(name, payload):
    name = ("minimq." + name).encode() + b"\0"
    body = struct.pack("!I", len(name)) + name + payload
    return struct.pack("!I", len(body) + 4) + body + struct.pack("!I", zlib.adler32(body))


def receive(sock, size):
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise EOFError("broker closed before the complete response arrived")
        data.extend(chunk)
    return bytes(data)


class FrameTest(unittest.TestCase):
    def test_partial_and_consecutive_frames(self):
        # Protobuf fields 1 and 2 are the request and channel IDs.
        ids = b"\x0a\x01r\x12\x01c"
        opened = frame("openChannelRequest", ids)
        closed = frame("closeChannelRequest", ids)
        expected = frame("basicCommonResponse", ids + b"\x18\x01")
        with socket.create_connection(("127.0.0.1", 8085), timeout=3) as sock:
            sock.sendall(opened[:3])
            sock.settimeout(0.1)
            with self.assertRaises(socket.timeout):
                sock.recv(1)
            sock.settimeout(3)
            sock.sendall(opened[3:] + closed)
            self.assertEqual(receive(sock, 2 * len(expected)), expected * 2)

    def test_large_response_to_slow_reader(self):
        # A four-MiB request ID is echoed in the response. Its Protobuf length
        # is encoded as a varint, independently of the outer frame length.
        ids = b"\x0a\x80\x80\x80\x02" + b"r" * (4 * 1024 * 1024) + b"\x12\x01c"
        expected = frame("basicCommonResponse", ids + b"\x18\x01")
        with socket.create_connection(("127.0.0.1", 8085), timeout=5) as sock:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 128 * 1024)
            sock.sendall(frame("openChannelRequest", ids))
            self.assertEqual(receive(sock, len(expected)), expected)

    def test_bad_checksum_closes_connection(self):
        data = bytearray(frame("openChannelRequest", b""))
        data[-1] ^= 1
        with socket.create_connection(("127.0.0.1", 8085), timeout=3) as sock:
            sock.sendall(data)
            self.assertEqual(sock.recv(1), b"")


if __name__ == "__main__":
    unittest.main()

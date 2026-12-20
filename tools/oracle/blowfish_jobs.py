#!/usr/bin/env python3
"""Jobs for tools/oracle/blowfish_oracle.c: key and data pairs, in hex
("*": no SetKey, the first job, on a fresh cipher).

Keys of every length from 1 to 72 bytes and 0, data of lengths around the
8-byte block (0 to 17, 24, 56, 64, 72), the classic all-zero and all-one
vectors, and the game's own 56-byte key length. Deterministic."""
import random

rng = random.Random(20261220)


def hexs(data):
    return data.hex() if data else '-'


jobs = []
jobs.append((None, bytes.fromhex('0011223344556677')))  # a fresh cipher, no key
jobs.append((bytes(8), bytes(8)))
jobs.append((b'\xff' * 8, b'\xff' * 8))
jobs.append((bytes.fromhex('0123456789abcdef'), bytes(8)))
jobs.append((bytes.fromhex('fedcba9876543210'), bytes.fromhex('0123456789abcdef')))
for length in range(0, 73):
    key = bytes(rng.randrange(256) for _ in range(length))
    data = bytes(rng.randrange(256) for _ in range(16))
    jobs.append((key, data))
for length in list(range(0, 18)) + [24, 56, 64, 72]:
    key = bytes(rng.randrange(256) for _ in range(56))
    data = bytes(rng.randrange(256) for _ in range(length))
    jobs.append((key, data))
for _ in range(40):
    key = bytes(rng.randrange(256) for _ in range(56))
    data = bytes(rng.randrange(256) for _ in range(8))
    jobs.append((key, data))
jobs.append((bytes(8), bytes(8)))
jobs.append((bytes(8), bytes(13)))  # a key then data that is not whole blocks
for key, data in jobs:
    print('*' if key is None else hexs(key), hexs(data))

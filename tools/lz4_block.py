#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/lz4_block.py
# =============================================================================
#  The LZ4 block format, written by the host tools and read back by them: the board only carries the
#  decompressor (`lib/lz4`), because a board that reads does not compress, and the packs are built here.
#
#  A block is a row of sequences: a token byte whose high nibble is the literal count and whose low
#  nibble is the match count minus four (fifteen in a nibble hands the rest to 255-valued extra bytes),
#  the literals, a two-byte little-endian offset and the match. The last sequence has literals only.
#  The encoder is a greedy hash chain with lazy matching, which is what makes the RLE2 atlases of the
#  packs compress; the decoder is the reference loop and is used to check the packs from the host.
# =============================================================================

HASH_LOG = 15
MIN_MATCH = 4
LAST_LITERALS = 5
MF_LIMIT = 12
MAX_DISTANCE = 65535


def compress(data, depth=8):
    """An LZ4 block that unpacks to `data`."""
    src = bytes(data)
    n = len(src)
    if n == 0:
        return b"\x00"
    head = [-1] * (1 << HASH_LOG)
    prev = [-1] * n

    def hash_at(i):
        value = int.from_bytes(src[i:i + MIN_MATCH], "little")
        return ((value * 2654435761) & 0xFFFFFFFF) >> (32 - HASH_LOG)

    def insert(i):
        h = hash_at(i)
        prev[i] = head[h]
        head[h] = i

    def match_length(ref, at):
        if ref < 0 or at - ref > MAX_DISTANCE or src[ref:ref + MIN_MATCH] != src[at:at + MIN_MATCH]:
            return 0
        length = MIN_MATCH
        limit = n - LAST_LITERALS - at
        while length < limit and src[ref + length] == src[at + length]:
            length += 1
        return length

    out = bytearray()
    anchor = 0
    at = 0
    limit = n - MF_LIMIT
    while at < limit:
        h = hash_at(at)
        ref = head[h]
        best, best_ref = 0, -1
        steps = 0
        while ref >= 0 and at - ref <= MAX_DISTANCE and steps < depth:
            length = match_length(ref, at)
            if length > best:
                best, best_ref = length, ref
                if length >= 64:
                    break
            ref = prev[ref]
            steps += 1
        insert(at)
        if best < MIN_MATCH:
            at += 1
            continue
        if at + 1 < limit and match_length(head[hash_at(at + 1)], at + 1) > best + 1:
            at += 1
            continue
        literals = at - anchor
        match_code = best - MIN_MATCH
        token = (15 if literals >= 15 else literals) << 4 | (15 if match_code >= 15 else match_code)
        out.append(token)
        if literals >= 15:
            rest = literals - 15
            while rest >= 255:
                out.append(255)
                rest -= 255
            out.append(rest)
        out += src[anchor:at]
        out += (at - best_ref).to_bytes(2, "little")
        if match_code >= 15:
            rest = match_code - 15
            while rest >= 255:
                out.append(255)
                rest -= 255
            out.append(rest)
        end = at + best
        for pos in range(at + 1, min(end, limit)):
            insert(pos)
        at = end
        anchor = end
    literals = n - anchor
    out.append((15 if literals >= 15 else literals) << 4)
    if literals >= 15:
        rest = literals - 15
        while rest >= 255:
            out.append(255)
            rest -= 255
        out.append(rest)
    out += src[anchor:]
    return bytes(out)


def decompress(block, plain_size):
    """The bytes of an LZ4 block, which must be exactly `plain_size` long."""
    src = bytes(block)
    n = len(src)
    if n == 0:
        raise ValueError("the LZ4 block is empty")
    out = bytearray()
    at = 0
    while True:
        if at >= n:
            raise ValueError("the LZ4 block ended in the middle of a sequence")
        token = src[at]
        at += 1
        literals = token >> 4
        if literals == 15:
            while True:
                if at >= n:
                    raise ValueError("the LZ4 block ended in a length")
                extra = src[at]
                at += 1
                literals += extra
                if extra != 255:
                    break
        if literals > n - at:
            raise ValueError("the LZ4 block ended in its literals")
        out += src[at:at + literals]
        at += literals
        if len(out) > plain_size:
            raise ValueError("the LZ4 block unpacks to more than the %d bytes its header says" % plain_size)
        if at >= n:
            break
        if n - at < 2:
            raise ValueError("the LZ4 block ended in an offset")
        offset = int.from_bytes(src[at:at + 2], "little")
        at += 2
        if offset == 0 or offset > len(out):
            raise ValueError("the LZ4 block copies from before its start")
        match = token & 0x0F
        if match == 15:
            while True:
                if at >= n:
                    raise ValueError("the LZ4 block ended in a length")
                extra = src[at]
                at += 1
                match += extra
                if extra != 255:
                    break
        match += MIN_MATCH
        for _ in range(match):
            out.append(out[-offset])
        if len(out) > plain_size:
            raise ValueError("the LZ4 block unpacks to more than the %d bytes its header says" % plain_size)
    if len(out) != plain_size:
        raise ValueError("the LZ4 block unpacks to %d bytes and its header says %d" % (len(out), plain_size))
    return bytes(out)

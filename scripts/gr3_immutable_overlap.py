"""Lossless build-time sharing of aligned, contiguous immutable byte payloads.

pack_immutable(manifest, blob) returns a deep-copied manifest and packed bytes.
Logical asset order and every field except offset are preserved. No planes are
split: each published interval is byte-for-byte the complete original payload.
This helper neither changes runtime descriptors nor authorizes overlap there;
builders/auditors must verify the returned intervals before adopting them.
"""
from array import array
from copy import deepcopy
import hashlib


def _sha(data):
    return hashlib.sha256(data).hexdigest()


def _aligned_find(haystack, needle, alignment):
    position = haystack.find(needle)
    while position >= 0 and position % alignment:
        position = haystack.find(needle, (position // alignment + 1) * alignment)
    return position


def _prefix_lengths(words):
    result = array('I', [0]) * len(words)
    matched = 0
    for index in range(1, len(words)):
        while matched and words[index] != words[matched]:
            matched = result[matched - 1]
        if words[index] == words[matched]:
            matched += 1
        result[index] = matched
    return result


def _overlaps(payloads, alignment):
    """KMP on exact alignment-sized blocks; no probabilistic hash equality."""
    count = len(payloads)
    weights = [[0] * count for _ in payloads]
    if count < 2:
        return weights
    sizes = sorted((len(raw), index) for index, raw in enumerate(payloads))
    blocks = {}

    def tokens(raw):
        result = array('I')
        for offset in range(0, len(raw), alignment):
            chunk = raw[offset:offset + alignment]
            token = blocks.get(chunk)
            if token is None:
                token = len(blocks) + 1
                blocks[chunk] = token
            result.append(token)
        return result

    prefixes, suffixes = [], []
    for index, raw in enumerate(payloads):
        largest_other = sizes[-2][0] if sizes[-1][1] == index else sizes[-1][0]
        limit = min(len(raw), largest_other)
        prefixes.append(tokens(raw[:limit]))
        suffixes.append(tokens(raw[-limit:]))
    failure = [_prefix_lengths(words) for words in prefixes]
    for left, suffix in enumerate(suffixes):
        for right, prefix in enumerate(prefixes):
            if left == right:
                continue
            limit = min(len(suffix), len(prefix))
            matched = 0
            for word in suffix[len(suffix) - limit:]:
                while matched and word != prefix[matched]:
                    matched = failure[right][matched - 1]
                if word == prefix[matched]:
                    matched += 1
            weights[left][right] = matched * alignment
    return weights


def _physical_order(weights):
    """Deterministic greedy path cover; never worse than logical root order."""
    count = len(weights)
    parent = list(range(count))
    successor = [None] * count
    predecessor = [None] * count

    def component(index):
        while parent[index] != index:
            parent[index] = parent[parent[index]]
            index = parent[index]
        return index

    edges = sorted((-weight, left, right) for left, row in enumerate(weights)
                   for right, weight in enumerate(row) if left != right and weight)
    for _, left, right in edges:
        if successor[left] is not None or predecessor[right] is not None:
            continue
        a, b = component(left), component(right)
        if a == b:
            continue
        parent[a] = b
        successor[left], predecessor[right] = right, left
    order = []
    for index in range(count):
        if predecessor[index] is None:
            while index is not None:
                order.append(index)
                index = successor[index]
    logical = list(range(count))

    def score(values):
        return sum(weights[a][b] for a, b in zip(values, values[1:]))

    return order if score(order) > score(logical) else logical


def pack_immutable(manifest, blob, *, alignment=64, reorder=True):
    """Pack full hash-verified payloads by exact aligned containment/overlap.

    Positive extents must be alignment multiples. Offsets are relative to the
    returned blob, whose eventual base must have the same alignment. Asset
    offsets may alias or partially overlap only where the original bytes agree.
    Raises ValueError on malformed/stale input; never mutates the input manifest.
    Reordering is deterministic and is a heuristic, not a global optimum claim.
    """
    if type(alignment) is not int or not 1 <= alignment <= 65536 or alignment & (alignment - 1):
        raise ValueError('alignment must be a bounded positive power of two')
    if type(reorder) is not bool or not isinstance(blob, (bytes, bytearray, memoryview)):
        raise ValueError('immutable bytes and boolean reorder required')
    blob = bytes(blob)
    if not isinstance(manifest, dict) or not isinstance(manifest.get('assets'), list):
        raise ValueError('manifest assets list required')
    source_sha = _sha(blob)
    if 'blob_length' in manifest and (type(manifest['blob_length']) is not int or manifest['blob_length'] != len(blob)):
        raise ValueError('source blob length differs')
    if 'blob_sha256' in manifest and manifest['blob_sha256'] != source_sha:
        raise ValueError('source blob hash differs')
    payloads = []
    for index, asset in enumerate(manifest['assets']):
        if not isinstance(asset, dict):
            raise ValueError('asset record required')
        offset, size = asset.get('offset'), asset.get('length')
        if (type(offset) is not int or type(size) is not int or offset < 0 or size <= 0
                or (offset % alignment) or (size % alignment) or offset > len(blob) - size):
            raise ValueError(f'asset {index} has an invalid aligned extent')
        raw = blob[offset:offset + size]
        if asset.get('sha256') != _sha(raw):
            raise ValueError(f'asset {index} hash differs')
        payloads.append(raw)
    roots, aliases = [], {}
    for index in sorted(range(len(payloads)), key=lambda i: (-len(payloads[i]), i)):
        for root in roots:
            at = _aligned_find(payloads[root], payloads[index], alignment)
            if at >= 0:
                aliases[index] = (root, at)
                break
        else:
            roots.append(index)
            aliases[index] = (index, 0)
    roots.sort()
    root_payloads = [payloads[index] for index in roots]
    weights = _overlaps(root_payloads, alignment)
    order = _physical_order(weights) if reorder else list(range(len(roots)))
    packed = bytearray()
    locations = {}
    previous = None
    for position in order:
        overlap = weights[previous][position] if previous is not None else 0
        locations[roots[position]] = len(packed) - overlap
        packed.extend(root_payloads[position][overlap:])
        previous = position
    offsets = [locations[root] + relative for root, relative in (aliases[i] for i in range(len(payloads)))]
    packed = bytes(packed)
    strategy = 'reordered-overlap' if reorder else 'logical-overlap'
    if len(packed) > len(blob):
        packed = blob
        offsets = [asset['offset'] for asset in manifest['assets']]
        strategy = 'retained-smaller-source'
    result = deepcopy(manifest)
    for index, (asset, offset, raw) in enumerate(zip(result['assets'], offsets, payloads)):
        if offset % alignment or packed[offset:offset + len(raw)] != raw:
            raise ValueError(f'packed asset {index} failed exact readback')
        asset['offset'] = offset
    result['blob_length'] = len(packed)
    result['blob_sha256'] = _sha(packed)
    result['packing'] = dict(schema='m10v-immutable-overlap/v1', alignment=alignment,
        strategy=strategy, source_blob_length=len(blob), source_blob_sha256=source_sha,
        source_saved_bytes=len(blob) - len(packed), logical_assets=len(payloads),
        unique_roots=len(roots), aliased_assets=len(payloads) - len(roots),
        physical_root_order=[] if strategy == 'retained-smaller-source' else [roots[index] for index in order],
        overlap_bytes=sum(map(len, root_payloads)) - len(packed),
        fidelity='every complete contiguous payload verified byte-for-byte')
    return result, packed

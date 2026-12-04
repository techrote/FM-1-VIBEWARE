"""Shared portable input witnesses for actual browser and native parser/CLI tests."""
import copy
import json


def parity_cases(doc):
    def dump(obj):
        return json.dumps(obj, ensure_ascii=False, separators=(',', ':'))

    def variant(**kwargs):
        return dump({**doc, **kwargs})

    def settings(**kwargs):
        return variant(preparation={**doc['preparation'], **kwargs})

    canonical = dump(doc)
    decimal = copy.deepcopy(doc)
    decimal['version'] = 1.0
    p = decimal['preparation']
    p['bodies'] = [[float(v) for v in body] for body in p['bodies']]
    p['links'] = [float(v) for v in p['links']]
    p['gain'] = float(p['gain'])
    p['velocity'] = float(p['velocity'])
    padded = canonical + ' ' * (4096 - len(canonical.encode('utf-8')))
    assert len(padded.encode('utf-8')) == 4096
    cases = [
        ('canonical', canonical, True),
        ('decimal-version', variant(version=1.0), True),
        ('exponent-version', variant(version=1.0).replace('"version":1.0', '"version":1e0', 1), True),
        ('all-decimal-controls', dump(decimal), True),
        ('boolean-version', variant(version=True), False),
        ('fractional-version', variant(version=1.5), False),
        ('boolean-control', settings(gain=True), False),
        ('fractional-control', settings(gain=0.5), False),
        ('out-of-range-link', settings(links=[128, 0, 0, 0, 0, 0]), False),
        ('4096-bytes', padded, True),
        ('4097-bytes', padded + ' ', False),
        ('1000-CJK', settings(name='界' * 1000), True),
        ('1500-CJK', settings(name='界' * 1500), False),
        ('oversized-emoji', settings(name='🎵' * 1100), False),
        ('NaN-ignored-field', variant(extra=float('nan')), False),
        ('Infinity-ignored-field', variant(extra=float('inf')), False),
    ]
    assert len(cases[12][1]) < 4096 < len(cases[12][1].encode('utf-8'))
    return cases

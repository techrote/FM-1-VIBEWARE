# SPDX-License-Identifier: MIT
"""Common local sequencer performance witness; no remote pattern-edit claim."""


def qualify_sequence(route, endpoint, grimoire):
    """Exercise the same touchscreen and note stream on either real consumer."""
    def action(command):
        before = len(endpoint.sent)
        state = route.action(command)
        packets = endpoint.sent[before:]
        notes = [list(m[14:16]) for m in packets if m[6] == 7]
        return state, notes, packets

    state, _, _ = action("page sequence")
    seq = state["sequence"]
    assert state["sequenceSupported"] and not seq["running"]
    assert seq["bpm"] == 120 and seq["length"] == 16
    first, rest, second = seq["steps"][:3]
    assert first["enabled"] and not rest["enabled"] and second["enabled"]
    assert first["gate"] == 65
    state, notes, _ = action("tap 40 140")
    assert state["sequence"]["running"] and not notes
    state, notes, packets = action("tick 0")
    assert state["sequence"]["playhead"] == 0
    assert notes == [[first["note"], first["velocity"]]], notes
    if grimoire:
        mutations = [m for m in packets if m[6] in (5, 7)]
        assert [m[6] for m in mutations] == [5, 7]
        assert list(mutations[0][14:16]) == [0, ((first["note"] - 36) * 127 + 22) // 23]
    first_pcm = endpoint.advance(81)
    assert first_pcm["nonzero"] > 128, first_pcm
    state, notes, _ = action("tick 81")
    assert notes == [[first["note"], 0]], notes
    endpoint.advance(44)
    state, notes, _ = action("tick 44")
    assert state["sequence"]["playhead"] == 1 and not notes
    endpoint.advance(125)
    state, notes, _ = action("tick 125")
    assert state["sequence"]["playhead"] == 2
    assert notes == [[second["note"], second["velocity"]]], notes
    second_pcm = endpoint.advance(40)
    assert second_pcm["nonzero"] > 128, second_pcm
    # Manual performance takes ownership of a sounding local sequence note.
    state, notes, _ = action("note 52 110")
    assert notes == [[second["note"], 0], [52, 110]], notes
    assert not state["sequence"]["running"] and state["noteHeld"]
    manual_pcm = endpoint.advance(100)
    assert manual_pcm["nonzero"] > 128, manual_pcm
    state, _, _ = action("panic")
    assert not state["noteHeld"] and not state["sequence"]["running"]
    endpoint.advance(40)
    tail = endpoint.advance(80)
    assert tail["nonzero"] == 0, tail
    state, notes, _ = action("tick 500")
    assert not notes and not state["sequence"]["running"]
    retired_tail = endpoint.advance(80)
    assert retired_tail["nonzero"] == 0, retired_tail
    return {"scope": "local CYD sequence; not remote pattern editing",
            "first": first_pcm, "second": second_pcm, "manual": manual_pcm,
            "first_note": first["note"], "second_note": second["note"],
            "rest_step": 1, "manual_note": 52, "panic_tail": tail,
            "retired_tail": retired_tail}

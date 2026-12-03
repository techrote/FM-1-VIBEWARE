"""Render an editable Habitat score using the packaged native two-core executable."""
import argparse
import array
import pathlib
import subprocess
import sys
import tempfile
import wave

HERE = pathlib.Path(__file__).resolve().parent

def split_pcm(data, channels):
    if len(data) % (2 * channels):
        raise ValueError("incomplete PCM frame")
    samples = array.array("h")
    samples.frombytes(data)
    if sys.byteorder != "little":
        samples.byteswap()
    return [samples[i::channels] for i in range(channels)]

def wav(path, tracks):
    frames = array.array("h")
    for values in zip(*tracks):
        frames.extend(values)
    if sys.byteorder != "little":
        frames.byteswap()
    with wave.open(str(path), "wb") as out:
        out.setparams((len(tracks), 2, 24000, 0, "NONE", "not compressed"))
        out.writeframes(frames.tobytes())

def render(environment, music, destination, chunk):
    if destination.exists():
        raise FileExistsError(destination)
    if not 1 <= chunk <= 256:
        raise ValueError("chunk outside 1..256")
    with tempfile.TemporaryDirectory(prefix="habitat score ") as temp:
        raw = pathlib.Path(temp) / "stems.raw"
        result = subprocess.run(
            [str(HERE / "habitat_performance.exe"), str(environment.resolve()),
             str(music.resolve()), str(raw), str(chunk)],
            cwd=HERE, capture_output=True, check=True)
        tracks = split_pcm(raw.read_bytes(), 3)
        if not tracks[0] or any(any(t[-2400:]) for t in tracks):
            raise ValueError("missing terminal silence")
        destination.mkdir(parents=False, exist_ok=False)
        wav(destination / "resonators.wav", tracks[:2])
        wav(destination / "ecology.wav", tracks[2:])
        # Fixed headroom mix for convenient audition; stems remain untouched.
        mix = [array.array("h", ((2*x+e)//3 for x,e in zip(t, tracks[2])))
               for t in tracks[:2]]
        wav(destination / "monitor.wav", mix)
        (destination / "ecology.csv").write_bytes(result.stderr)
        (destination / "spatial.csv").write_bytes(result.stdout)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("environment", type=pathlib.Path)
    parser.add_argument("music", type=pathlib.Path)
    parser.add_argument("destination", type=pathlib.Path)
    parser.add_argument("--chunk", type=int, default=173)
    a = parser.parse_args()
    render(a.environment, a.music, a.destination, a.chunk)

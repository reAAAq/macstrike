"""Exercise local voice transport without recording a physical microphone."""
import argparse
from array import array
import math
from pathlib import Path
import wave

from test_year2019 import Scenario, run


class Voice(Scenario):
    movie_audio = True

    def launch_args(self):
        return super().launch_args() + [
            "-macstrike2020", "+developer", "1", "+voice_forcemicrecord", "0",
            "+voice_inputfromfile", "1", "+voice_record_steam", "0", "+voice_vox", "0",
        ]

    def play(self, send, ready, game, output):
        ready(10)
        send("rocket_continue; jointeam 3; bot_stop 1; snd_mute_losefocus 0", 2)
        send("voice_enable 1; voice_loopback 1; voice_showincoming 1; voice_recordtofile 1", 1)
        reply = send("voice_inputfromfile; sv_voicecodec; voice_vox", 1)
        if '"voice_inputfromfile" = "1"' not in reply or '"sv_voicecodec" = "vaudio_celt"' not in reply:
            raise RuntimeError("File-only CELT input not selected")
        source = game / "voice_input.wav"
        captured = game / "voice_micdata.wav"
        decoded = game / "voice_decompressed.wav"
        for file in (source, captured, decoded):
            if file.is_symlink():
                raise RuntimeError("Need private WAV paths")
            file.unlink(missing_ok=True)
        rate = 22050
        samples = array("h", (int(10000 * math.sin(2 * math.pi * 440 * i / rate)) for i in range(rate)))

        def tone(hz):
            with wave.open(str(source), "wb") as wav:
                wav.setparams((1, 2, hz, 0, "NONE", ""))
                wav.writeframes(samples.tobytes())

        for invalid in ("missing", "truncated", "rate"):
            if invalid == "truncated":
                tone(rate)
                source.write_bytes(source.read_bytes()[:-2])
            if invalid == "rate":
                tone(44100)
            reply = send("+voicerecord", .45) + send("-voicerecord", .45)
            if "Capture cancelled" not in reply or captured.exists() or decoded.exists():
                raise RuntimeError(f"Invalid {invalid} input: {reply[-300:]}")

        tone(rate)
        send("+voicerecord", 2.5)
        send("-voicerecord", 1)

        def pcm(file):
            with wave.open(str(file)) as wav:
                if (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) != (rate, 1, 2):
                    raise RuntimeError(wav.getparams())
                return array("h", wav.readframes(wav.getnframes()))

        if pcm(captured) != samples:
            raise RuntimeError("PCM changed before encoding")
        heard = pcm(decoded)
        if len(heard) < rate * .85 or len(heard) % 512:
            raise RuntimeError(f"Unexpected decoded sample count {len(heard)}")
        # Ignore the leading codec delay. Estimate dominant frequency by
        # checking the DFT coefficient at 440 Hz against nearby frequencies.
        window = heard[2048:16384]

        def amplitude(hz):
            step = 2 * math.pi * hz / rate
            return 2 * math.hypot(*(sum(y * fun(step * n) for n, y in enumerate(window))
                                    for fun in (math.sin, math.cos))) / len(window)

        peak = amplitude(440)
        if peak < max(500, 8 * amplitude(410), 8 * amplitude(470)):
            raise RuntimeError(f"Expected a 440 Hz voice signal, amplitude {peak:.1f}")
        print(f"{rate} Hz, {len(samples)} sent, {len(heard)} decoded, tone amplitude {peak:.1f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=(64, 128), default=64)
    args = parser.parse_args()
    run(args.game, args.output, scenario=Voice("voice", args.rate))

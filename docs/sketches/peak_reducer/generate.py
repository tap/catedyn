# Copyright 2026 Timothy Place
"""Render the speech fixtures locally with Flite 2.2. No downloaded audio."""
import ctypes as ct
from pathlib import Path
import tempfile
from scipy.io import wavfile

SENTENCES = (
    b'Please pick up the phone. I will call you back in twenty minutes.',
    b'Can you hear me clearly? The traffic is pretty heavy this morning.',
    b'Check the speaker volume and turn left at the next stop sign.',
)


def generate():
    folder = Path('speech')
    folder.mkdir(exist_ok=True)
    flite = ct.CDLL('libflite.so.1', mode=ct.RTLD_GLOBAL)
    flite.flite_init()
    speak = flite.flite_text_to_speech
    speak.argtypes = [ct.c_char_p, ct.c_void_p, ct.c_char_p]
    speak.restype = ct.c_float
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory) / 'line.wav'
        for name in ('slt', 'rms', 'awb', 'kal16'):
            lib = ct.CDLL(f'libflite_cmu_us_{name}.so.1')
            register = getattr(lib, f'register_cmu_us_{name}')
            register.restype = ct.c_void_p
            voice = register(None)
            if not voice:
                raise RuntimeError(name)
            for phrase in SENTENCES:
                speak(phrase, voice, bytes(tmp))
                fs, x = wavfile.read(tmp)
                tmp.unlink()
                if fs != 16000 or x.ndim != 1:
                    raise ValueError(name)
                wavfile.write(folder / f'{name}_{phrase.split()[0].decode()}.wav', fs, x)


if __name__ == '__main__':
    generate()

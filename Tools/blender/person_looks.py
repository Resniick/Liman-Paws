"""The eight people of the harbor: what makes each of them look like themselves."""
from dataclasses import dataclass


@dataclass
class Look:
    # 0 or 1 is ordinary for most of these; see person_shape.py for what they do.
    face_width: float = 1.0
    jaw: float = 0.5
    chin: float = 0.0
    neck: float = 1.0
    adam: bool = False
    age: float = 0.0
    cheeks: float = 0.0
    brow: float = 0.5
    eyes_apart: float = 1.0
    eye_open: float = 1.0
    eye_tilt: float = 4.0
    nose_length: float = 0.0
    nose_width: float = 1.0
    nose_hump: float = 0.0
    nose_up: float = 0.0
    lips: float = 0.5
    mouth_width: float = 1.0
    mouth_up: float = 0.05
    build: float = 1.0
    belly: float = 0.0
    bust: float = 0.0
    hips: float = 0.0
    hands: float = 1.0
    size: float = 1.0           # height, compared with 174 cm
    skin: str = "#d9a684"
    red: str = "#b5655a"        # lips
    hair: str = "#2a1c16"
    eyes: str = "#5a3a1e"
    stubble: float = 0.0        # a shaved beard that shows
    beard: float = 0.0
    moustache: float = 0.0
    grey: str = ""              # hairs of another color among the rest, and all of the brows and the beard
    freckles: float = 0.0
    made_up: float = 0.0        # a little around the eyes


LOOKS = {
    "Ayse": Look(face_width=1.05, jaw=0.15, chin=-0.2, neck=0.84, age=0.45, cheeks=1.2, brow=-0.1, eye_open=1.05, lips=0.65, mouth_width=0.95, nose_length=-0.1, nose_width=1.0, eye_tilt=2, build=1.02, belly=0.55, bust=0.9, hips=0.9, hands=0.92,
                 size=0.94, skin="#d3a07c", red="#a85a50", hair="#3a2a20", eyes="#4a3018", made_up=0.3),
    "Kemal": Look(face_width=1.03, jaw=0.95, chin=0.2, neck=1.12, adam=True, age=0.8, brow=1.0, eye_open=0.82, nose_length=0.8, nose_width=1.18, nose_hump=0.35, lips=0.2, mouth_up=-0.12, eye_tilt=0, build=1.05, belly=0.35, hands=1.1,
                 size=1.01, skin="#bd8462", red="#9a5a4c", hair="#8f8980", eyes="#4d5a5e", beard=1.0, moustache=1.0, grey="#5c5750"),
    "Elif": Look(face_width=0.99, jaw=-0.15, chin=-0.45, neck=0.74, cheeks=1.0, brow=-0.25, eye_open=1.14, eye_tilt=7, nose_length=-0.75, nose_width=0.80, nose_up=0.35, lips=1.0, mouth_width=0.92, build=0.89, bust=0.6, hips=0.6, hands=0.84,
                 size=0.95, skin="#dcab88", red="#b4524f", hair="#24170f", eyes="#4a2c14", made_up=0.7),
    "Osman": Look(face_width=1.05, jaw=0.8, neck=1.1, adam=True, age=1.0, cheeks=0.9, brow=0.8, eye_open=0.80, nose_length=0.6, nose_width=1.25, nose_hump=0.15, lips=0.25, mouth_up=-0.1, eye_tilt=-2, build=1.07, belly=1.25, hands=1.06,
                 size=0.98, skin="#cf9b78", red="#a0605a", hair="#d8d2c6", eyes="#5a4224", stubble=0.5, moustache=1.0, grey="#b9b2a4"),
    "Zeynep": Look(face_width=1.0, jaw=0.0, chin=-0.25, neck=0.76, cheeks=0.9, brow=-0.2, eye_open=1.12, eye_tilt=5, nose_length=-0.25, nose_width=0.90, nose_hump=0.1, lips=0.9, mouth_width=0.97, build=0.90, bust=0.65, hips=0.7, hands=0.85,
                 size=0.97, skin="#e6bd9c", red="#b85a50", hair="#7a3517", eyes="#5d6a3a", freckles=1.0, made_up=0.6),
    "Deniz": Look(face_width=1.0, jaw=0.85, chin=0.15, neck=1.02, adam=True, brow=0.7, eye_open=0.95, nose_length=0.35, nose_width=1.05, nose_hump=0.2, lips=0.6, mouth_width=1.06, build=1.0, hands=1.0,
                 size=1.03, skin="#b07a57", red="#8e5046", hair="#17110d", eyes="#33200f", stubble=1.0),
    "Ihsan": Look(face_width=0.98, jaw=0.6, chin=0.1, neck=0.92, adam=True, age=1.0, cheeks=0.2, brow=0.9, eye_open=0.78, eye_tilt=-3, nose_length=0.9, nose_width=1.1, nose_hump=0.4, lips=0.15, mouth_up=-0.05, build=0.94, belly=0.2, hands=1.04,
                  size=0.96, skin="#bf8b68", red="#955a50", hair="#e4e0d8", eyes="#4a3620", beard=1.0, moustache=1.0, grey="#cfcabd"),
    "Yusuf": Look(face_width=1.06, jaw=0.7, chin=0.05, neck=1.08, adam=True, age=0.3, cheeks=0.8, brow=0.8, eye_open=0.96, eye_tilt=3, nose_length=0.4, nose_width=1.15, nose_hump=0.15, lips=0.5, mouth_width=1.1, mouth_up=0.2, build=1.04, belly=0.45, hands=1.05,
                  size=1.0, skin="#b9805c", red="#9a5248", hair="#140e0a", eyes="#2e1c0e", stubble=0.6, moustache=1.0, grey="#171009"),
}

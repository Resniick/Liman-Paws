"""Helpers for building MetaSounds from a script. Used by the other scripts in this folder."""
import unreal

_LITERALS = unreal.MetasoundFrontendLiteralBlueprintAccess
_OK = unreal.MetaSoundBuilderResult.SUCCEEDED


def _checked(result, what):
    """Builder calls return their value together with a result flag. Raises unless it says success."""
    values = result if isinstance(result, tuple) else (result,)
    if values[-1] != _OK:
        raise RuntimeError(f"MetaSound: {what} failed")
    return values[0]


def _literal(value):
    if isinstance(value, bool):
        return _LITERALS.create_bool_meta_sound_literal(value)
    if isinstance(value, int):
        return _LITERALS.create_int_meta_sound_literal(value)
    return _LITERALS.create_float_meta_sound_literal(float(value))


class Sound:
    """
    A mono MetaSound under construction.

    Nodes are added with add(). An input can be a number, or the output of another node: out(node, "Audio").
    """

    def __init__(self, name, one_shot):
        self.name = name
        subsystem = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem)
        made = subsystem.create_source_builder(name, unreal.MetaSoundOutputAudioFormat.MONO, one_shot)
        if made[-1] != _OK:
            raise RuntimeError(f"MetaSound: could not start {name}")
        self.builder, self.on_play, self._on_finished, self._audio_out = made[0], made[1], made[2], made[3]

    def add(self, class_name, inputs):
        """class_name is (namespace, name, variant), as MetaSoundEditorSubsystem.describe_node_class takes it."""
        node = _checked(
            self.builder.add_node_by_class_name(unreal.MetasoundFrontendClassName(*class_name)), f"adding {class_name}")
        for pin, value in inputs.items():
            handle = _checked(self.builder.find_node_input_by_name(node, pin), f"{class_name} input '{pin}'")
            self._set(handle, value, f"{class_name} input '{pin}'")
        return node

    def out(self, node, pin):
        return _checked(self.builder.find_node_output_by_name(node, pin), f"output '{pin}'")

    def parameter(self, name, default):
        """A number the game can change while the sound plays."""
        return _checked(self.builder.add_graph_input_node(name, "Float", _literal(float(default))), f"parameter {name}")

    def play(self, audio):
        """What is heard."""
        self._set(self._audio_out[0], audio, "audio output")

    def finish_on(self, trigger):
        """Ends a one-shot sound."""
        self._set(self._on_finished, trigger, "finish trigger")

    def save(self, folder):
        editor = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem)
        path = f"{folder}/{self.name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        asset = _checked(editor.build_to_asset(self.builder, "Liman Paws", self.name, folder), f"saving {self.name}")
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {path}")
        unreal.log(f"made {path}")
        return asset

    def _set(self, handle, value, what):
        if isinstance(value, (bool, int, float)):
            _checked(self.builder.set_node_input_default(handle, _literal(value)), f"setting {what}")
        else:
            _checked(self.builder.connect_nodes(value, handle), f"connecting {what}")


# Node classes used in this project.
SINE = ("UE", "Sine", "Audio")
SAW = ("UE", "Saw", "Audio")
NOISE = ("UE", "Noise", "Audio")
LFO = ("UE", "LFO", "Audio")
LADDER = ("UE", "Ladder Filter", "Audio")
FILTER = ("UE", "State Variable Filter", "Audio")
ENVELOPE = ("AD Envelope", "AD Envelope", "Float")
MULTIPLY_AUDIO = ("UE", "Multiply", "Audio by Float")
MULTIPLY = ("UE", "Multiply", "Float")
ADD = ("UE", "Add", "Float")
MAP_RANGE = ("MapRange", "MapRange", "Float")


def mixer(channels):
    return ("AudioMixer", f"Audio Mixer (Mono, {channels})", "")

"""Run with this project's UE editor Python commandlet. Never overwrite existing maps."""
import unreal

mode = unreal.load_class(None, "/Script/ProjectDistill.SceneTransitionTestGameMode")
if mode is None:
    raise RuntimeError("Build ProjectDistillEditor before generating fixtures")
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
for name in ("Transition_A", "Transition_B"):
    path = "/Game/Tests/SceneTransition/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log("Keeping existing fixture: " + path)
        continue
    if not levels.new_level(path):
        raise RuntimeError("Failed to create " + path)
    world = unreal.EditorLevelLibrary.get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode)
    if not levels.save_current_level():
        raise RuntimeError("Failed to save " + path)
unreal.log("SceneTransition fixtures ready")

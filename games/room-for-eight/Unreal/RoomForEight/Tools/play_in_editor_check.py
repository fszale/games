"""Runs the scripted lane checks inside a real Play In Editor session, then closes the editor.

  UnrealEditor.exe RoomForEight.uproject -ExecCmds="py C:/full/path/Tools/play_in_editor_check.py" -RFETest
-ExecutePythonScript would close the editor as soon as this script returns. Add -RenderOffscreen to keep the editor window hidden. Results are the RFETEST lines in the log.
"""
import unreal

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
state = {"started": False, "frames": 0}


def tick(_delta):
    state["frames"] += 1
    playing = levels.is_in_play_in_editor()
    if playing and not state["started"]:
        state["started"] = True
        unreal.log("RFE_PIE started")
    if (state["started"] and not playing) or (not state["started"] and state["frames"] > 3000):
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.log("RFE_PIE finished" if state["started"] else "RFE_PIE never started")
        unreal.SystemLibrary.quit_editor()


levels.load_level("/Game/Maps/SingingCut")
handle = unreal.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()

import ctypes
import math
import struct
import time
import wave
from ctypes import wintypes
from pathlib import Path

import pytest
from pywinauto import Application, Desktop, keyboard

REPO_ROOT = Path(__file__).resolve().parents[2]
EXE_PATH = REPO_ROOT / "build" / "Release" / "a11y_soundfont.exe"

user32 = ctypes.windll.user32
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
WM_COMMAND = 0x0111
VK_ESCAPE = 0x1B
VK_F2 = 0x71
VK_F6 = 0x75


class GUITHREADINFO(ctypes.Structure):
    _fields_ = [
        ("cbSize", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("hwndActive", wintypes.HWND),
        ("hwndFocus", wintypes.HWND),
        ("hwndCapture", wintypes.HWND),
        ("hwndMenuOwner", wintypes.HWND),
        ("hwndMoveSize", wintypes.HWND),
        ("hwndCaret", wintypes.HWND),
        ("rcCaret", wintypes.RECT),
    ]


def _read_pe_imports(exe_path: Path) -> list[str]:
    data = exe_path.read_bytes()
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    assert data[pe_off : pe_off + 4] == b"PE\0\0"
    num_sec, = struct.unpack_from("<H", data, pe_off + 6)
    opt_size, = struct.unpack_from("<H", data, pe_off + 20)
    opt_off = pe_off + 24
    magic, = struct.unpack_from("<H", data, opt_off)
    dd_off = opt_off + (112 if magic == 0x20B else 96)
    imp_rva, _ = struct.unpack_from("<II", data, dd_off + 8)
    sec_off = opt_off + opt_size
    sections = []
    for i in range(num_sec):
        s = sec_off + i * 40
        vsize, vaddr, rsize, rptr = struct.unpack_from("<IIII", data, s + 8)
        sections.append((vaddr, max(vsize, rsize), rptr))

    def rva_to_off(rva: int) -> int:
        for va, sz, rp in sections:
            if va <= rva < va + sz:
                return rp + (rva - va)
        raise ValueError(f"Unmapped RVA {hex(rva)}")

    off = rva_to_off(imp_rva)
    dlls: list[str] = []
    while True:
        _, _, _, name_rva, _ = struct.unpack_from("<IIIII", data, off)
        if name_rva == 0:
            break
        noff = rva_to_off(name_rva)
        end = data.index(b"\0", noff)
        dlls.append(data[noff:end].decode("ascii", errors="replace"))
        off += 20
    return dlls


def _has_foreground(win) -> bool:
    try:
        win.set_focus()
        time.sleep(0.05)
    except Exception:
        pass
    fg = user32.GetForegroundWindow()
    if not fg:
        return False
    fg_pid = wintypes.DWORD()
    win_pid = wintypes.DWORD()
    user32.GetWindowThreadProcessId(fg, ctypes.byref(fg_pid))
    user32.GetWindowThreadProcessId(win.handle, ctypes.byref(win_pid))
    return fg_pid.value == win_pid.value


def _thread_focus_hwnd(win) -> int:
    tid = user32.GetWindowThreadProcessId(win.handle, None)
    gti = GUITHREADINFO()
    gti.cbSize = ctypes.sizeof(GUITHREADINFO)
    user32.GetGUIThreadInfo(tid, ctypes.byref(gti))
    return int(gti.hwndFocus or 0)


def _focused_info(win) -> tuple[str, str]:
    from pywinauto.uia_defines import IUIA
    from pywinauto.uia_element_info import UIAElementInfo

    hwnd = _thread_focus_hwnd(win)
    if hwnd:
        elem = IUIA().iuia.ElementFromHandle(hwnd)
        info = UIAElementInfo(elem)
        return (info.control_type or "", info.name or "")
    raw = IUIA().iuia.GetFocusedElement()
    info = UIAElementInfo(raw)
    return (info.control_type or "", info.name or "")


def _send_vk(win, vk_code: int, sendkeys_seq: str) -> None:
    if _has_foreground(win):
        keyboard.send_keys(sendkeys_seq)
    else:
        target = _thread_focus_hwnd(win) or win.handle
        user32.PostMessageW(target, WM_KEYDOWN, vk_code, 0)
        user32.PostMessageW(target, WM_KEYUP, vk_code, 0)


def _find_menu_id(hmenu: int, substr: str) -> int | None:
    cnt = user32.GetMenuItemCount(hmenu)
    buf = ctypes.create_unicode_buffer(256)
    for i in range(cnt):
        sub = user32.GetSubMenu(hmenu, i)
        if sub:
            res = _find_menu_id(sub, substr)
            if res is not None:
                return res
        else:
            user32.GetMenuStringW(hmenu, i, buf, 256, 0x400)
            if substr in buf.value.replace("&", ""):
                return user32.GetMenuItemID(hmenu, i)
    return None


def _trigger_menu_shortcut(win, substr: str, sendkeys_seq: str) -> None:
    if _has_foreground(win):
        keyboard.send_keys(sendkeys_seq)
        return
    hmenu = user32.GetMenu(win.handle)
    cmd_id = _find_menu_id(hmenu, substr)
    assert cmd_id is not None and cmd_id > 0, f"Menu item '{substr}' not found in HMENU"
    user32.PostMessageW(win.handle, WM_COMMAND, cmd_id, 0)


def _find_dialog(win, *, title: str | None = None, title_re: str | None = None, timeout: float = 5.0):
    kwargs = {"control_type": "Window"}
    if title is not None:
        kwargs["title"] = title
    if title_re is not None:
        kwargs["title_re"] = title_re

    deadline = time.time() + timeout
    while time.time() < deadline:
        for root in (win, Desktop(backend="uia")):
            try:
                spec = root.child_window(**kwargs)
                if spec.exists(timeout=0.15):
                    return spec
            except Exception:
                pass
        time.sleep(0.1)
    raise AssertionError(f"Dialog not found (title={title}, title_re={title_re})")


def _close_dialog_escape_or_cancel(dlg, win) -> None:
    if _has_foreground(win):
        keyboard.send_keys("{ESC}")
        time.sleep(0.25)
    if dlg.exists(timeout=0.2):
        user32.PostMessageW(dlg.handle, WM_KEYDOWN, VK_ESCAPE, 0)
        user32.PostMessageW(dlg.handle, WM_KEYUP, VK_ESCAPE, 0)
        time.sleep(0.25)
    if dlg.exists(timeout=0.2):
        for btn_title in ("Cancel", "Close", "No"):
            try:
                btn = dlg.child_window(title=btn_title, control_type="Button")
                if btn.exists(timeout=0.15):
                    btn.invoke()
                    break
            except Exception:
                pass
    deadline = time.time() + 5.0
    while dlg.exists(timeout=0.1) and time.time() < deadline:
        time.sleep(0.1)
    assert not dlg.exists(timeout=0.1), "Dialog failed to close"


def _assert_all_interactive_controls_named(root_wrapper) -> list[str]:
    interactive_types = {
        "Button",
        "CheckBox",
        "ComboBox",
        "Edit",
        "List",
        "ListItem",
        "MenuBar",
        "MenuItem",
        "RadioButton",
        "Slider",
        "Spinner",
        "Tab",
        "Tree",
        "DataGrid",
    }
    unnamed: list[str] = []
    for ctrl in root_wrapper.descendants():
        ctype = ctrl.element_info.control_type or ""
        if ctype not in interactive_types:
            continue
        parent = ctrl.parent()
        parent_type = parent.element_info.control_type if parent else ""
        if ctype == "Button" and parent_type in {"ScrollBar", "Spinner", "ComboBox"}:
            continue
        if ctype == "Edit" and parent_type == "Spinner":
            if not (ctrl.element_info.name or "").strip() and not (parent.element_info.name or "").strip():
                unnamed.append(f"{ctype} (inside {parent_type})")
            continue
        name = (ctrl.element_info.name or "").strip()
        if not name:
            unnamed.append(f"{ctype} (auto_id={ctrl.element_info.automation_id})")
    return unnamed


@pytest.fixture
def launched_app():
    assert EXE_PATH.exists(), f"Missing binary: {EXE_PATH}"
    app = Application(backend="uia").start(f'"{EXE_PATH}"', wait_for_idle=False)
    win = app.window(title="a11y soundfont")
    win.wait("visible", timeout=15)
    time.sleep(0.5)
    yield app, win
    try:
        if win.exists(timeout=1):
            win.close()
            time.sleep(0.3)
            for root in (win, Desktop(backend="uia")):
                prompt = root.child_window(title="Unsaved Changes", control_type="Window")
                if prompt.exists(timeout=0.5):
                    prompt.child_window(title="No", control_type="Button").invoke()
                    break
    except Exception:
        pass
    try:
        app.kill(soft=True)
    except Exception:
        pass


def test_executable_has_zero_qt_or_unbundled_dlls():
    assert EXE_PATH.exists()
    dlls = [d.lower() for d in _read_pe_imports(EXE_PATH)]
    forbidden_prefixes = ("qt", "libssl", "libcrypto", "vorbis", "ogg", "flac", "sndfile", "z.dll", "zlib", "wxmsw")
    bad = [d for d in dlls if d.startswith(forbidden_prefixes)]
    assert not bad, f"Unexpected external DLL dependencies found: {bad}"


def test_all_interactive_controls_have_accessible_names_and_f6_cycles(launched_app):
    _, win = launched_app

    unnamed = _assert_all_interactive_controls_named(win)
    assert not unnamed, f"Unnamed interactive UIA controls found: {unnamed}"

    # 1. Tree should initially have focus
    ctype, cname = _focused_info(win)
    assert ctype in {"Tree", "TreeItem"} and "Tree" in cname, f"Expected initial focus on Tree, got {ctype} ({cname})"

    # 2. F6 cycles: Tree -> Detail Editor -> Audition Bar -> Tree
    _send_vk(win, VK_F6, "{F6}")
    time.sleep(0.25)
    ctype_editor, name_editor = _focused_info(win)
    assert ctype_editor in {"Edit", "Tab", "List"}, f"Expected Editor focus after F6, got {ctype_editor} ({name_editor})"

    _send_vk(win, VK_F6, "{F6}")
    time.sleep(0.25)
    ctype_audition, name_audition = _focused_info(win)
    assert "QWERTY" in name_audition or ctype_audition in {"CheckBox", "Button"}, (
        f"Expected Audition Bar control after second F6, got {ctype_audition} ({name_audition})"
    )

    _send_vk(win, VK_F6, "{F6}")
    time.sleep(0.25)
    ctype_back, cname_back = _focused_info(win)
    assert ctype_back in {"Tree", "TreeItem"} and "Tree" in cname_back, (
        f"Expected Tree focus after third F6, got {ctype_back} ({cname_back})"
    )


def test_settings_dialog_keyboard_accessibility_and_escape(launched_app):
    _, win = launched_app

    _trigger_menu_shortcut(win, "Preferences", "^,")
    dlg = _find_dialog(win, title="Preferences & Audio/MIDI Settings")

    unnamed = _assert_all_interactive_controls_named(dlg.wrapper_object())
    assert not unnamed, f"Unnamed controls inside Settings dialog: {unnamed}"

    _close_dialog_escape_or_cancel(dlg, win)


def test_create_instrument_and_f2_generator_edit_restores_focus(launched_app):
    _, win = launched_app

    _trigger_menu_shortcut(win, "New Instrument", "^+i")
    new_dlg = _find_dialog(win, title="New Instrument")
    unnamed_new = _assert_all_interactive_controls_named(new_dlg.wrapper_object())
    assert not unnamed_new, f"Unnamed controls inside New Instrument dialog: {unnamed_new}"

    new_dlg.child_window(control_type="Edit").set_edit_text("A11yPiano")
    new_dlg.child_window(title="OK", control_type="Button").invoke()
    new_dlg.wait_not("visible", timeout=5)
    time.sleep(0.3)

    # All newly shown Instrument editor controls must have valid accessible names
    unnamed_after = _assert_all_interactive_controls_named(win)
    assert not unnamed_after, f"Unnamed controls in Instrument Editor view: {unnamed_after}"

    # Switch to Editor Detail Pane via F6 and verify SF2 Generators Table is reachable
    _send_vk(win, VK_F6, "{F6}")
    time.sleep(0.25)

    gen_table = win.child_window(title="SF2 Generators Table")
    gen_table.wait("visible", timeout=5)
    # Trigger F2 on SF2 Generators Table to open accessible Edit Generator dialog
    if _has_foreground(win):
        gen_table.set_focus()
        time.sleep(0.15)
        keyboard.send_keys("{F2}")
    else:
        user32.PostMessageW(gen_table.handle, WM_KEYDOWN, VK_F2, 0)
        user32.PostMessageW(gen_table.handle, WM_KEYUP, VK_F2, 0)

    edit_dlg = _find_dialog(win, title_re="Edit Generator:.*")
    unnamed_gen = _assert_all_interactive_controls_named(edit_dlg.wrapper_object())
    assert not unnamed_gen, f"Unnamed controls inside Edit Generator dialog: {unnamed_gen}"

    _close_dialog_escape_or_cancel(edit_dlg, win)
    time.sleep(0.25)

    ctype, cname = _focused_info(win)
    assert ctype in {"List", "ListItem", "DataGrid"} or "Generators" in cname, (
        f"Expected focus restored to Generators table, got {ctype} ({cname})"
    )


def test_tree_multiselect_space_ctrl_a_escape_and_batch_bind(launched_app):
    _, win = launched_app

    # Create two Instruments and one Preset
    for inst_name in ("BatchInstA", "BatchInstB"):
        _trigger_menu_shortcut(win, "New Instrument", "^+i")
        dlg = _find_dialog(win, title="New Instrument")
        dlg.child_window(control_type="Edit").set_edit_text(inst_name)
        dlg.child_window(title="OK", control_type="Button").invoke()
        dlg.wait_not("visible", timeout=5)
        time.sleep(0.2)

    _trigger_menu_shortcut(win, "New Preset", "^+p")
    prst_dlg = _find_dialog(win, title="New Preset")
    prst_dlg.child_window(control_type="Edit").set_edit_text("BatchPreset")
    prst_dlg.child_window(title="OK", control_type="Button").invoke()
    prst_dlg.wait_not("visible", timeout=5)
    time.sleep(0.2)

    tree = win.child_window(title="SoundFont Structure Tree", control_type="Tree")
    tree.wait("visible", timeout=5)

    # Expand Instruments node and locate BatchInstA / BatchInstB
    inst_root = tree.child_window(title_re="Instruments.*", control_type="TreeItem")
    inst_root.expand()
    time.sleep(0.2)

    inst_a = tree.child_window(title_re="BatchInstA.*", control_type="TreeItem")
    inst_b = tree.child_window(title_re="BatchInstB.*", control_type="TreeItem")
    inst_a.select()
    time.sleep(0.15)

    # Space marks BatchInstA, then Down + Space marks BatchInstB without losing BatchInstA
    if _has_foreground(win):
        tree.set_focus()
        time.sleep(0.1)
        keyboard.send_keys("{SPACE}")
        time.sleep(0.15)
        keyboard.send_keys("{DOWN}")
        time.sleep(0.15)
        keyboard.send_keys("{SPACE}")
    else:
        inst_a.set_focus()
        user32.PostMessageW(tree.handle, WM_KEYDOWN, 0x20, 0)
        user32.PostMessageW(tree.handle, WM_KEYUP, 0x20, 0)
        time.sleep(0.15)
        inst_b.select()
        user32.PostMessageW(tree.handle, WM_KEYDOWN, 0x20, 0)
        user32.PostMessageW(tree.handle, WM_KEYUP, 0x20, 0)
    time.sleep(0.2)

    assert "[Selected]" in tree.child_window(title_re="BatchInstA.*", control_type="TreeItem").window_text()
    assert "[Selected]" in tree.child_window(title_re="BatchInstB.*", control_type="TreeItem").window_text()

    # Escape clears selection marks
    if _has_foreground(win):
        keyboard.send_keys("{ESC}")
    else:
        user32.PostMessageW(tree.handle, WM_KEYDOWN, VK_ESCAPE, 0)
        user32.PostMessageW(tree.handle, WM_KEYUP, VK_ESCAPE, 0)
    time.sleep(0.2)

    assert "[Selected]" not in tree.child_window(title_re="BatchInstA.*", control_type="TreeItem").window_text()
    assert "[Selected]" not in tree.child_window(title_re="BatchInstB.*", control_type="TreeItem").window_text()

    # Shift+Down marks contiguous range when foreground is active, then Escape clears again
    if _has_foreground(win):
        inst_a.select()
        tree.set_focus()
        time.sleep(0.1)
        keyboard.send_keys("+{DOWN}")
        time.sleep(0.2)
        assert "[Selected]" in tree.child_window(title_re="BatchInstA.*", control_type="TreeItem").window_text()
        assert "[Selected]" in tree.child_window(title_re="BatchInstB.*", control_type="TreeItem").window_text()
        keyboard.send_keys("{ESC}")
        time.sleep(0.2)

    # Ctrl+A marks all Instruments in the group, then Bind Instrument to Preset... binds both
    if _has_foreground(win):
        keyboard.send_keys("^a")
    else:
        inst_a.select()
        user32.PostMessageW(tree.handle, WM_KEYDOWN, 0x20, 0)
        user32.PostMessageW(tree.handle, WM_KEYUP, 0x20, 0)
        time.sleep(0.1)
        inst_b.select()
        user32.PostMessageW(tree.handle, WM_KEYDOWN, 0x20, 0)
        user32.PostMessageW(tree.handle, WM_KEYUP, 0x20, 0)
    time.sleep(0.2)

    assert "[Selected]" in tree.child_window(title_re="BatchInstA.*", control_type="TreeItem").window_text()
    assert "[Selected]" in tree.child_window(title_re="BatchInstB.*", control_type="TreeItem").window_text()

    hmenu = user32.GetMenu(win.handle)
    cmd_id = _find_menu_id(hmenu, "Bind Instrument to Preset")
    assert cmd_id is not None and cmd_id > 0
    user32.PostMessageW(win.handle, WM_COMMAND, cmd_id, 0)

    bind_dlg = _find_dialog(win, title="Bind Instrument to Preset")
    bind_dlg.child_window(title="OK", control_type="Button").invoke()
    bind_dlg.wait_not("visible", timeout=5)
    time.sleep(0.3)

    prst_item = tree.child_window(title_re="BatchPreset.*2 layers.*", control_type="TreeItem")
    assert prst_item.exists(timeout=3)


def _write_stereo_sine_wav(path: Path, freq_hz: float = 440.0, rate: int = 44100, seconds: float = 1.0) -> None:
    total_frames = int(rate * seconds)
    buf = bytearray()
    for i in range(total_frames):
        s = int(16000.0 * math.sin(2.0 * math.pi * freq_hz * i / rate))
        buf += struct.pack("<hh", s, s)
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        wf.writeframes(bytes(buf))


def test_stereo_sample_group_autotune_and_toggle_audition(launched_app, tmp_path):
    _, win = launched_app
    wav_path = tmp_path / "snare.wav"
    _write_stereo_sine_wav(wav_path, freq_hz=440.0, rate=44100, seconds=1.0)

    hmenu = user32.GetMenu(win.handle)
    cmd_id = _find_menu_id(hmenu, "Import Audio Samples")
    assert cmd_id is not None and cmd_id > 0
    user32.PostMessageW(win.handle, WM_COMMAND, cmd_id, 0)

    file_dlg = _find_dialog(win, title="Import Audio Samples", timeout=6.0)
    # Win32 common file dialog File name edit box
    name_edit = file_dlg.child_window(title="File name:", control_type="Edit")
    if not name_edit.exists(timeout=1.0):
        name_edit = file_dlg.child_window(control_type="Edit")
    name_edit.set_edit_text(str(wav_path))
    time.sleep(0.15)
    open_btn = file_dlg.child_window(auto_id="1", control_type="Button")
    if open_btn.exists(timeout=1.0):
        open_btn.invoke()
    else:
        file_dlg.child_window(title="Open", control_type="Button", found_index=0).invoke()
    file_dlg.wait_not("visible", timeout=5)
    time.sleep(0.4)

    tree = win.child_window(title="SoundFont Structure Tree", control_type="Tree")
    tree.wait("visible", timeout=5)

    group_item = tree.child_window(title_re=r"snare \(Stereo Group,.*", control_type="TreeItem")
    assert group_item.exists(timeout=5), "Stereo group node 'snare' should appear under Samples"

    # Expand with UIA expand (equivalent to Right Arrow) and verify L/R children
    group_item.expand()
    time.sleep(0.25)
    left_item = tree.child_window(title_re=r"snare_L \(Sample, Left,.*", control_type="TreeItem")
    right_item = tree.child_window(title_re=r"snare_R \(Sample, Right,.*", control_type="TreeItem")
    assert left_item.exists(timeout=3)
    assert right_item.exists(timeout=3)

    # Select parent stereo group node and verify Sample Editor UIA names
    group_item.select()
    time.sleep(0.25)
    unnamed = _assert_all_interactive_controls_named(win)
    assert not unnamed, f"Unnamed controls in Stereo Sample Editor view: {unnamed}"

    # Auto-Loop and Auto-Tune Pitch on the stereo group must update BOTH L and R
    win.child_window(title="Auto-Loop", control_type="Button").invoke()
    time.sleep(0.3)
    win.child_window(title="Auto-Tune Root Key and Pitch", control_type="Button").invoke()
    time.sleep(0.3)

    assert tree.child_window(title_re=r"snare \(Stereo Group,.*Root A4, Loop .*", control_type="TreeItem").exists(timeout=3)
    assert tree.child_window(title_re=r"snare_L \(Sample, Left,.*Root A4, Loop .*", control_type="TreeItem").exists(timeout=3)
    assert tree.child_window(title_re=r"snare_R \(Sample, Right,.*Root A4, Loop .*", control_type="TreeItem").exists(timeout=3)

    # Audition Sample toggles Play <-> Stop cleanly
    aud_btn = win.child_window(title="Audition Sample", control_type="Button")
    aud_btn.invoke()
    time.sleep(0.2)
    stop_btn = win.child_window(title="Stop Sample Audition", control_type="Button")
    assert stop_btn.exists(timeout=3)
    stop_btn.invoke()
    time.sleep(0.2)
    assert win.child_window(title="Audition Sample", control_type="Button").exists(timeout=3)

    # Audition Bar Play/Stop Reference Note (F9) toggles cleanly as well
    ref_play = win.child_window(title="Play Reference Note (F9)", control_type="Button")
    ref_play.invoke()
    time.sleep(0.2)
    ref_stop = win.child_window(title="Stop Reference Note (F9)", control_type="Button")
    assert ref_stop.exists(timeout=3)
    ref_stop.invoke()
    time.sleep(0.2)
    assert win.child_window(title="Play Reference Note (F9)", control_type="Button").exists(timeout=3)


def test_instrument_stereo_zone_group_and_paired_editing(launched_app, tmp_path):
    _, win = launched_app
    wav_path = tmp_path / "snare.wav"
    _write_stereo_sine_wav(wav_path, freq_hz=440.0, rate=44100, seconds=0.5)

    hmenu = user32.GetMenu(win.handle)
    import_cmd = _find_menu_id(hmenu, "Import Audio Samples")
    assert import_cmd is not None and import_cmd > 0
    user32.PostMessageW(win.handle, WM_COMMAND, import_cmd, 0)

    file_dlg = _find_dialog(win, title="Import Audio Samples", timeout=6.0)
    name_edit = file_dlg.child_window(title="File name:", control_type="Edit")
    if not name_edit.exists(timeout=1.0):
        name_edit = file_dlg.child_window(control_type="Edit")
    name_edit.set_edit_text(str(wav_path))
    time.sleep(0.15)
    open_btn = file_dlg.child_window(auto_id="1", control_type="Button")
    if open_btn.exists(timeout=1.0):
        open_btn.invoke()
    else:
        file_dlg.child_window(title="Open", control_type="Button", found_index=0).invoke()
    file_dlg.wait_not("visible", timeout=5)
    time.sleep(0.4)

    tree = win.child_window(title="SoundFont Structure Tree", control_type="Tree")
    tree.wait("visible", timeout=5)
    sample_group = tree.child_window(title_re=r"snare \(Stereo Group,.*", control_type="TreeItem")
    sample_group.select()
    time.sleep(0.2)

    # Bind stereo sample group to a newly auto-created Instrument
    bind_cmd = _find_menu_id(hmenu, "Bind Sample to Instrument")
    assert bind_cmd is not None and bind_cmd > 0
    user32.PostMessageW(win.handle, WM_COMMAND, bind_cmd, 0)
    time.sleep(0.4)

    zone_group = tree.child_window(title_re=r"snare \(Stereo Zone, Keys C-1-G9, Vel 0-127.*", control_type="TreeItem")
    assert zone_group.exists(timeout=5), "Expected collapsible Stereo Zone node under Instrument"

    # Expand Stereo Zone node and confirm both L and R child zones exist
    zone_group.expand()
    time.sleep(0.25)
    assert tree.child_window(title_re=r"snare_L \(Zone, Left, Keys C-1-G9, Vel 0-127\)", control_type="TreeItem").exists(timeout=3)
    assert tree.child_window(title_re=r"snare_R \(Zone, Right, Keys C-1-G9, Vel 0-127\)", control_type="TreeItem").exists(timeout=3)

    # Re-select parent Stereo Zone node and verify UIA names & Pan Mixed state
    zone_group.select()
    time.sleep(0.25)
    unnamed = _assert_all_interactive_controls_named(win)
    assert not unnamed, f"Unnamed controls in Stereo Zone Editor view: {unnamed}"

    gen_table = win.child_window(title="SF2 Generators Table")
    gen_table.wait("visible", timeout=5)

    def _row_texts(row_prefix: str) -> list[str]:
        row_item = gen_table.child_window(title_re=f"^{row_prefix}.*", control_type="ListItem")
        if not row_item.exists(timeout=1.5):
            row_item = gen_table.child_window(title_re=f"^{row_prefix}.*", control_type="DataItem")
        return [t for t in row_item.texts() if t]

    pan_texts = " | ".join(_row_texts("Pan"))
    assert "Mixed (L: -50.000, R: 50.000)" in pan_texts, f"Expected Mixed pan on stereo zone, got: {pan_texts}"

    # Edit Velocity range once on the parent Stereo Zone node
    vel_row = gen_table.child_window(title_re="^Velocity range.*", control_type="ListItem")
    if not vel_row.exists(timeout=1.5):
        vel_row = gen_table.child_window(title_re="^Velocity range.*", control_type="DataItem")
    vel_row.select()
    time.sleep(0.15)
    win.child_window(title_re="Edit Parameter.*", control_type="Button").invoke()

    vel_dlg = _find_dialog(win, title_re=r"Edit Generator: Velocity range.*")
    unnamed_vel = _assert_all_interactive_controls_named(vel_dlg.wrapper_object())
    assert not unnamed_vel, f"Unnamed controls in Edit Velocity range dialog: {unnamed_vel}"
    vel_dlg.child_window(control_type="Edit").set_edit_text("64-127")
    vel_dlg.child_window(title="OK", control_type="Button").invoke()
    vel_dlg.wait_not("visible", timeout=5)
    time.sleep(0.3)

    # Edit Key range once on the parent Stereo Zone node
    key_row = gen_table.child_window(title_re="^Key range.*", control_type="ListItem")
    if not key_row.exists(timeout=1.5):
        key_row = gen_table.child_window(title_re="^Key range.*", control_type="DataItem")
    key_row.select()
    time.sleep(0.15)
    win.child_window(title_re="Edit Parameter.*", control_type="Button").invoke()

    key_dlg = _find_dialog(win, title_re=r"Edit Generator: Key range.*")
    key_dlg.child_window(control_type="Edit").set_edit_text("C2-C4")
    key_dlg.child_window(title="OK", control_type="Button").invoke()
    key_dlg.wait_not("visible", timeout=5)
    time.sleep(0.3)

    # Pan must remain Mixed (-50 / +50) while parent + BOTH L/R children reflect Keys C2-C4, Vel 64-127
    pan_after = " | ".join(_row_texts("Pan"))
    assert "Mixed (L: -50.000, R: 50.000)" in pan_after, f"Pan should remain preserved, got: {pan_after}"

    updated_group = tree.child_window(title_re=r"snare \(Stereo Zone, Keys C2-C4, Vel 64-127.*", control_type="TreeItem")
    assert updated_group.exists(timeout=3)
    assert tree.child_window(title_re=r"snare_L \(Zone, Left, Keys C2-C4, Vel 64-127\)", control_type="TreeItem").exists(timeout=3)
    assert tree.child_window(title_re=r"snare_R \(Zone, Right, Keys C2-C4, Vel 64-127\)", control_type="TreeItem").exists(timeout=3)

    # Duplicate Stereo Zone Group atomically, then Undo back to 1 group, then Delete both zones
    updated_group.select()
    time.sleep(0.15)
    dup_cmd = _find_menu_id(hmenu, "Duplicate Selected")
    assert dup_cmd is not None and dup_cmd > 0
    user32.PostMessageW(win.handle, WM_COMMAND, dup_cmd, 0)
    time.sleep(0.35)
    dup_matches = [
        item for item in tree.descendants(control_type="TreeItem")
        if (item.element_info.name or "").startswith("snare (Stereo Zone, Keys C2-C4, Vel 64-127")
    ]
    assert len(dup_matches) == 2, f"Expected 2 Stereo Zone groups after Duplicate, got {len(dup_matches)}"

    undo_cmd = _find_menu_id(hmenu, "Undo")
    assert undo_cmd is not None and undo_cmd > 0
    user32.PostMessageW(win.handle, WM_COMMAND, undo_cmd, 0)
    time.sleep(0.35)
    undo_matches = [
        item for item in tree.descendants(control_type="TreeItem")
        if (item.element_info.name or "").startswith("snare (Stereo Zone, Keys C2-C4, Vel 64-127")
    ]
    assert len(undo_matches) == 1, f"Expected 1 Stereo Zone group after Undo, got {len(undo_matches)}"

    tree.child_window(title_re=r"snare \(Stereo Zone, Keys C2-C4, Vel 64-127.*", control_type="TreeItem").select()
    time.sleep(0.15)
    del_cmd = _find_menu_id(hmenu, "Delete Selected")
    assert del_cmd is not None and del_cmd > 0
    user32.PostMessageW(win.handle, WM_COMMAND, del_cmd, 0)
    time.sleep(0.35)
    rem_matches = [
        item for item in tree.descendants(control_type="TreeItem")
        if "snare" in (item.element_info.name or "")
        and ("(Zone," in (item.element_info.name or "") or "(Stereo Zone," in (item.element_info.name or ""))
    ]
    assert not rem_matches, f"Expected all stereo zones deleted, remaining: {[m.element_info.name for m in rem_matches]}"




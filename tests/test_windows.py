"""Smoke-test the portable Windows GUI using an isolated example and recovery folder."""
import ctypes as ct
from ctypes import wintypes as wt
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess
import time

root=Path(__file__).resolve().parents[1]
u=ct.WinDLL('user32',use_last_error=True)
enum_proc=ct.WINFUNCTYPE(wt.BOOL,wt.HWND,wt.LPARAM)
u.EnumWindows.argtypes=[enum_proc,wt.LPARAM]
u.GetDlgItem.argtypes=[wt.HWND,ct.c_int]
u.GetDlgItem.restype=wt.HWND
u.SendMessageW.argtypes=[wt.HWND,wt.UINT,wt.WPARAM,wt.LPARAM]
u.SendMessageW.restype=wt.LPARAM
u.PostMessageW.argtypes=[wt.HWND,wt.UINT,wt.WPARAM,wt.LPARAM]
u.SetDlgItemInt.argtypes=[wt.HWND,ct.c_int,wt.UINT,wt.BOOL]
u.GetWindowThreadProcessId.argtypes=[wt.HWND,ct.POINTER(wt.DWORD)]
def windows(pid):
    result={}
    @enum_proc
    def visit(h,unused):
        process=wt.DWORD()
        u.GetWindowThreadProcessId(h,ct.byref(process))
        if process.value==pid:
            title=ct.create_unicode_buffer(256)
            u.GetWindowTextW(h,title,256)
            result[title.value]=h
        return True
    u.EnumWindows(visit,0)
    return result
def until(fn):
    for i in range(180):
        value=fn()
        if value:return value
        time.sleep(.05)
    raise AssertionError('Timed out waiting for '+repr(fn))
with TemporaryDirectory() as temp:
    env=dict(os.environ,LOCALAPPDATA=temp)
    start=subprocess.STARTUPINFO()
    start.dwFlags|=subprocess.STARTF_USESHOWWINDOW
    start.wShowWindow=0
    proc=subprocess.Popen([str(root/'dist/RibbonStudio.exe'),str(root/'examples/First-Light.rib')], env=env,startupinfo=start)
    try:
        def window(title):return until(lambda:windows(proc.pid).get(title))
        def cmd(h,id):u.PostMessageW(h,0x111,id,0)
        main=window('Ribbon Studio')
        cmd(main,3360)
        mixer=window('Mixing console')
        assert all(u.GetDlgItem(mixer,1000+10*c+k) for c in range(15) for k in range(6))
        fader=u.GetDlgItem(mixer,1000)
        u.SendMessageW(fader,0x405,1,36)
        u.SendMessageW(mixer,0x114,0,fader)
        cmd(mixer,1)
        until(lambda:'Mixing console' not in windows(proc.pid))
        cmd(main,3005)
        cmd(main,3361)
        wave=window('Waveform editor')
        def value(id):
            dest=ct.create_unicode_buffer(100)
            item=u.GetDlgItem(wave,id)
            if item:u.SendMessageW(item,0xD,100,ct.addressof(dest))
            return dest.value
        def set_value(id,number):
            buf=ct.create_unicode_buffer(str(number))
            assert u.SendMessageW(u.GetDlgItem(wave,id),0xc,0,ct.addressof(buf))
        until(lambda:value(712)=='11025')
        for id,num in [(711,100),(712,1100),(713,2)]:set_value(id,num)
        assert value(712)=='1100'
        cmd(wave,1)
        until(lambda:'Waveform editor' not in windows(proc.pid))
        cmd(main,3370)
        # WinMM CC messages from the disconnected test device.
        for value in (0,127,64):
            u.PostMessageW(main,0x3c3,0,0xb0|(74<<8)|(value<<16))
        u.PostMessageW(main,0x113,2,0)
        session=Path(temp)/'Ribbon Studio/Recovery.rib'
        until(lambda:session.is_file())
        text=session.read_text()
        assert 'wave 5 22050 1000' in text
        assert 'ccmap 20 75' in text
        assert 'mix 0 1 0 0.360' in text
        assert 'mix 5 1 0 0.504' in text
        cmd(main,3362)
        plug=window('Render a VST 3 plug-in')
        if os.environ.get('RIBBON_TEST_VST'):
            selector=u.GetDlgItem(plug,730)
            label=ct.create_unicode_buffer(os.environ['RIBBON_TEST_VST'])
            index=u.SendMessageW(selector,0x158,-1,ct.addressof(label))
            assert index>=0
            u.SendMessageW(selector,0x14e,index,0)
            cmd(plug,1)
        else:cmd(plug,2)
        until(lambda:'Render a VST 3 plug-in' not in windows(proc.pid))
        cmd(main,3306)
        playlist=window('Song arrangement')
        place=u.GetDlgItem(playlist,602)
        until(lambda:u.SendMessageW(place,0x18B,0,0)==8)
        u.SendMessageW(place,0x186,7,0)
        cmd(playlist,624)
        until(lambda:'Song arrangement' not in windows(proc.pid))
        cmd(main,3005)
        cmd(main,3380)
        lane=window('Track volume automation - Keys / E')
        cmd(lane,753)
        cmd(lane,1)
        until(lambda:'Track volume automation - Keys / E' not in windows(proc.pid))
        cmd(main,3380)
        lane=window('Track volume automation - Keys / E')
        cmd(lane,754)
        cmd(lane,2)
        until(lambda:'Track volume automation - Keys / E' not in windows(proc.pid))
        u.PostMessageW(main,0x113,2,0)
        until(lambda:'gainstep 4 5 15 100' in session.read_text())
        assert 'sequence AABACBDE' in session.read_text()
        assert 'gainstep 1 5 ' not in session.read_text()
        cmd(main,3381)
        live=window('Live master VST3')
        if os.environ.get('RIBBON_TEST_MASTER'):
            selector=u.GetDlgItem(live,730)
            label=ct.create_unicode_buffer(os.environ['RIBBON_TEST_MASTER'])
            index=u.SendMessageW(selector,0x158,-1,ct.addressof(label))
            assert index>=0
            u.SendMessageW(selector,0x14e,index,0)
            cmd(live,1)
            until(lambda:'Live master VST3' not in windows(proc.pid))
            u.PostMessageW(main,0x100,0x20,0)
            time.sleep(.65)
            cmd(main,3382)
            cmd(main,3382)
            u.PostMessageW(main,0x100,0x20,0)
            cmd(main,3383)
        else:
            cmd(live,2)
        cmd(main,3384)
        feedback=window('Feedback note')
        assert u.GetDlgItem(feedback,760)
        cmd(feedback,2)
        u.PostMessageW(main,0x10,0,0)
        assert proc.wait(timeout=10)==0
        print('PASS native console, fader, waveform trim, MIDI pickup and project recall data, offline plug-in, independent placement, automation recall, feedback and clean shutdown')
    finally:
        if proc.poll() is None:proc.kill();proc.wait()

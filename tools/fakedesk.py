# A stand-in for Explorer's desktop, off the screen, for tests of Desk: a window at -8000 with a small "icons" child above. fakedesk.py <file for its number> <width> <height>
import ctypes,sys
from ctypes import wintypes as w
u=ctypes.windll.user32; u.CreateWindowExW.restype=w.HWND; u.CreateWindowExW.argtypes=[w.DWORD,w.LPCWSTR,w.LPCWSTR,w.DWORD]+[ctypes.c_int]*4+[w.HWND,w.HMENU,w.HINSTANCE,w.LPVOID]
ctypes.windll.shcore.SetProcessDpiAwareness(2)
h=u.CreateWindowExW(0x08000080,'Static','fake desktop',0x80000000|0x02000000,-8000,0,int(sys.argv[2]),int(sys.argv[3]),None,None,None,None)
c=u.CreateWindowExW(0,'Static','icons',0x50000000,40,40,60,60,h,None,None,None)
u.ShowWindow(h,8); open(sys.argv[1],'w').write(str(h))
m=w.MSG()
while u.GetMessageW(ctypes.byref(m),None,0,0)>0: u.TranslateMessage(ctypes.byref(m)); u.DispatchMessageW(ctypes.byref(m))

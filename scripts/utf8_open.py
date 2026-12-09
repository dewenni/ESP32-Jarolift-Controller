# EspWebUI's build_webui.py opens the WebUI sources in text mode without an
# encoding. On Windows Python then uses the ANSI code page (cp1252) and fails on
# UTF-8 characters such as "●" or curly quotes. This pre-script makes UTF-8 the
# default for text files opened without an explicit encoding in this build
# process, like setting PYTHONUTF8=1 (the default from Python 3.15 on).
# Remove it once EspWebUI reads its sources with encoding="utf-8".
Import("env")
import builtins
import sys

if sys.platform == "win32" and not sys.flags.utf8_mode and not getattr(builtins.open, "_utf8_default", False):
    _open = builtins.open

    def _utf8_open(file, mode="r", buffering=-1, encoding=None, *args, **kwargs):
        if encoding is None and "b" not in mode:
            encoding = "utf-8"
        return _open(file, mode, buffering, encoding, *args, **kwargs)

    _utf8_open._utf8_default = True
    builtins.open = _utf8_open

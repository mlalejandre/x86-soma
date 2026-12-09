# SOMA_650_CI_MAC: para make comprueba-arm, los scripts de prueba creen estar en un Mac con Apple Silicon (y, como en la CI del
# Mac, sin torch)
import os, platform, sys
_u = os.uname()
class _U(tuple):
    sysname = "Darwin"; nodename = _u.nodename; release = "25.0.0"; version = _u.version; machine = "arm64"
os.uname = lambda: _U(("Darwin", _u.nodename, "25.0.0", _u.version, "arm64"))
platform.system = lambda: "Darwin"
platform.machine = lambda: "arm64"
sys.modules["torch"] = None

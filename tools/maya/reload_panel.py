"""Close the panel and open the version now on disk.

The panel chooses the mapping by itself: the test one while the robot address is
this machine, the measured one for any other.

In Maya's Script Editor (Python):
    import os
    panel = os.path.expandvars(r"%USERPROFILE%\\hexapod_maya_link\\reload_panel.py")
    exec(open(panel, encoding="utf-8").read())

The folder is found under the Windows home, because exec() gives no __file__ to
start from.
"""

import os
import sys

_here = os.path.join(os.environ["USERPROFILE"], "hexapod_maya_link")
if _here not in sys.path:
    sys.path.insert(0, _here)
if "hexapod_maya_link" in sys.modules:
    sys.modules["hexapod_maya_link"].close()
for _name in [
    n for n in sys.modules if n.startswith(("hexapod_link_", "hexapod_maya_link", "hexapod_rig"))
]:
    del sys.modules[_name]
import hexapod_maya_link  # noqa: E402

hexapod_maya_link.show()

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
# Every module of the panel, the sender of the poses included: one left in
# sys.modules stays the version Maya loaded first, whatever is on disk, and the
# new panel then calls an old sender.
_PANEL_MODULES = ("hexapod_link_", "hexapod_maya_link", "hexapod_rig", "hexapod_pose_sender")
for _name in [n for n in sys.modules if n.startswith(_PANEL_MODULES)]:
    del sys.modules[_name]
import hexapod_maya_link  # noqa: E402

hexapod_maya_link.show()

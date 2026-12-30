# OpenBC: openbc-play --music-fix.
#
# The game's combat music watches for enemies in range with the script
# Conditions/ConditionInRange. Each time its group of enemies changes, it sets
# itself up again from the start, event handlers included, and the handlers it
# had stay. The game adds the same handler as often as it is asked, so their
# number doubles with every new enemy ship, until the game stands still.
#
# Here a change of the group only looks again at who is in range. The handlers
# registered when the condition was made go on serving it.
#
# The game's Python imports "site" as it starts, from PYTHONPATH, which
# openbc-play sets to this folder. No file of the game is changed.
#
# Python 1.5.

import sys
import __builtin__

CONDITION = "Conditions.ConditionInRange"

_import = __builtin__.__import__
# Never let go of: a module that is freed has its names emptied, and every import
# of the game goes through one of ours.
_myself = sys.modules.get(__name__)

def _group_changed(self, pEvent):
	self.iNumInside = 0
	self.lsInsideObjects = []
	self.pCodeCondition.SetStatus(0)
	self.SetupProximitySphere()
	# For tests: how often this has run.
	self.__class__.openbc_looked_again = self.__class__.openbc_looked_again + 1

def _cure():
	module = sys.modules.get(CONDITION)
	condition = getattr(module, "ConditionInRange", None)
	if condition is None or getattr(condition, "openbc_looked_again", None) is not None:
		return
	# A mod's own condition without these is left alone.
	if not hasattr(condition, "GroupChanged") or not hasattr(condition, "SetupProximitySphere"):
		return
	condition.openbc_looked_again = 0
	condition.GroupChanged = _group_changed

# The condition imports itself by name each time one is made, before it registers
# anything, so it is changed before its first handler can run.
def _openbc_import(name, globals=None, locals=None, fromlist=None):
	module = _import(name, globals, locals, fromlist)
	if name == CONDITION:
		_cure()
	return module

__builtin__.__import__ = _openbc_import

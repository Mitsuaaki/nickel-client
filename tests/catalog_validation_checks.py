"""Exercise the catalogue checks against small mutations of real settings."""
import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import sync_catalog as catalog


class CatalogValidation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.modules = catalog.read_header()
        cls.by_id = {m["id"]: m for m in cls.modules}

    def reject(self, mid, key, **fields):
        module = copy.deepcopy(self.by_id[mid])
        row = next(s for s in module["settings"] if s["id"] == key)
        row.update(fields)
        with self.assertRaisesRegex(ValueError, mid):
            catalog.validate([module])

    def test_duplicates(self):
        with self.assertRaisesRegex(ValueError, "duplicate module"):
            catalog.validate([self.modules[0], self.modules[0]])
        self.reject("block_hit", "animation", id="trigger")

    def test_visibility(self):
        self.reject("custom_crosshair", "shape", dependsOn=0)
        self.reject("custom_crosshair", "pattern", dependsValue=10)
        self.reject("custom_crosshair", "pattern", dependsOn=-2)
        self.reject("nuker", "whitelisted_blocks", dependsOn=1)

    def test_defaults(self):
        self.reject("block_hit", "animation", kind="unresolved")
        self.reject("custom_sky", "mode", text="Missing")
        self.reject("item_esp", "render", text="Box,Missing")
        self.reject("quick_totem", "equip_key", kind="unsupported")
        self.reject("fast_bow", "speed", step=0)
        self.reject("fast_bow", "speed", number=11)
        self.reject("reach", "reach", text="0.1")

    def test_same_size_edit_changes_stamp(self):
        catalog.validate(self.modules)
        script = catalog.render(self.modules)
        self.assertNotEqual(catalog.stamp(self.modules, script),
                            catalog.stamp(self.modules, script.replace("Custom Sky", "Custom Sun")))


if __name__ == "__main__":
    unittest.main()

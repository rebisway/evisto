"""Material costs shared by mission crafting and the workshop display."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Recipe:
    item: str
    costs: tuple
    count: int = 1


AXE = Recipe("axe", (("wood",12),("flint",2)))
CAMPFIRE = Recipe("campfire", (("planks",2),))
TORCHES = Recipe("torches", (("coal",4),("planks",4)),4)
AWAKENING_RECIPES = (AXE,CAMPFIRE,TORCHES)

KEY_MOLD = Recipe("key mold", (("clay",1),))
FORGE_STEPS = {
    1: Recipe("reinforced pickaxe", (("copper",1),)),
    3: Recipe("charcoal", (("wood",3),),6),
    4: Recipe("kiln repaired", (("clay",12),("charcoal",2))),
    5: Recipe("alloy", (("copper",2),("iron",1),("charcoal",2))),
    6: Recipe("temple key", (("alloy",1),("key mold",1))),
    7: Recipe("twelve-tooth gear", (("copper",2),("iron",1),("charcoal",2))),
    8: Recipe("forge seal", (("twelve-tooth gear",1),)),
}
FORGE_RECIPES = tuple(FORGE_STEPS[i] for i in (1,3,4,5)) + (KEY_MOLD,) + tuple(FORGE_STEPS[i] for i in (6,7,8))


def awakening_recipe(step,inventory):
    if step==2:
        return Recipe(AXE.item,(("wood",max(12,inventory.get("wood",0))),("flint",2)))
    if step==4:
        return CAMPFIRE
    if step==5 and not inventory.get("torches",0):
        return TORCHES
    return None


def forge_recipe(stage,inventory):
    if stage==6 and not inventory.get("key mold",0):
        return KEY_MOLD
    return FORGE_STEPS.get(stage)

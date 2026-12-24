-- Script BABVIEW (OBJ) of the item COMMON in DYLAN.
-- The gallery of the babes. Runs on the player, who is invisible there and only the place the camera looks at.
script("BABVIEW", "OBJ", function(self, s)
    -- Loads the item BABES of this module, then goes on with the script "babview" in it.
    s:load_module_item("", "BABES", 1)
    self:spawn("babview")
end)

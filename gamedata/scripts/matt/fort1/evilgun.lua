-- Script evilGun (OBJ) of the item FORT1 in MATT.
-- Gives Evil Blasto (BLAS666, BLAS667) his usual gun, with a glow at it. Runs at the start of the fight and again when
-- the ammunition of a special weapon is used up.
script("evilGun", "OBJ", function(self, s)
    self:spawn(at("addgun"))
    s:wait(5)
    -- object_a is also the pickup BLAS667 wants to fetch. He therefore takes his gun for one for a moment and gives up
    -- again, as the gun is not marked as a pickup.
    self.object_a = self.gun
    if self.gun ~= 0 then
        local gun = s:with(self.object_a)
        gun:spawn("gunFX")
        local _ = s:end_with()
        -- script_short_a: ticks he is still invisible; then the gun is not to be seen either.
        if self.script_short_a ~= 0 then
            self.object_a.hidden = 1
        end
    end
end)

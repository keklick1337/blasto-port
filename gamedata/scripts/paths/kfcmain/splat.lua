-- Script sPlat (OBJ) of the item KFCMAIN in PATHS.
-- The actor bursts into pieces and green smoke and is gone. No script of the game starts it by name.
-- script_int_d: what flies around, from its character: 0xRRGGBB00 | type of the emitter.
script("sPlat", "OBJ", function(self, s)
    s:reserve(1)
    self.script_int_d = self:get_body_part_color(0)
    if self.script_int_d == 0 then
        -- Nothing set: 12 = pieces of an alien.
        self.script_int_d = 12
    end
    game.create_emitter(self.script_int_d & 255, self.pos_x, self.pos_y - 100, self.pos_z, 32, 0)
    if self.script_int_d & 2147483647 ~= 0 then
        -- s[-1] should be the emitter from above, but nothing writes it: it is 0, so no emitter gets the colour.
        game.set_emitter_color(s[-1], sar(self.script_int_d, 24) & 255, sar(self.script_int_d, 16) & 255, sar(self.script_int_d, 8) & 255)
    end
    game.create_emitter(3, self.pos_x, self.pos_y - 100, self.pos_z, 32, 0)
    self:remove_self_with_respawn(-1)
end)

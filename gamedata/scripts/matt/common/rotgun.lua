-- Script rotGun (OBJ) of the item COMMON in MATT.
-- The weapon model that turns on the display while the name of a new weapon is shown. The game makes it when the player
-- gets the weapon (draw_weapon_banner with the time 666).
-- script_short_a: number of the weapon. script_short_b: frames left, 3 seconds. object_a: second part of the nuke's
-- model.
script("rotGun", "OBJ", function(self, s)
    -- Placed relative to the screen, not in the level.
    self.screen_space = 1
    self.pos_x = 0
    self.pos_y = -35
    self.pos_z = 150
    self.rot_x = -50
    self.rot_y = 0
    self.rot_z = 0
    self.script_short_b = 90
    -- The launcher of the nuke gets its rocket.
    if self.script_short_a == 7 then
        self.object_a = self:spawn_attached_actor("NUKE2", "nothing", 5524546)
        self.object_a.pos_y = -20
        self.object_a.pos_z = 125
    end
    s:wait(1)
    while true do
        self.script_short_b = self.script_short_b - 1
        local frames_left = self.script_short_b
        local still_shown = self:draw_weapon_banner(self.script_short_a, self.script_short_b)
        -- 0 when the banner of another weapon has taken its place.
        if frames_left == 0 or still_shown == 0 then
            break
        end
        self.rot_y = self.rot_y + 100
        s:wait(1)
    end
    self:remove_self_with_respawn(-1)
end)

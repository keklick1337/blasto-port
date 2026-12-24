-- Script EGG (OBJ) of the item KFCMAIN in PATHS.
-- The egg that is dropped by the big bird that can be ridden (KFC): it falls, breaks on the ground, and a chicken
-- (script chicken) comes out. game.chicken_count holds the eggs and chickens of the player, one at a time.
-- script_int_c: 0 = the player dropped it, 1 = an enemy fired it (shot 22).
script("EGG", "OBJ", function(self, s)
    self:play_sound(game.get_enemy_sound_bank(), 39)
    self:enable_sense_update()
    -- 0x20000: stays when the player is far away.
    self:set_sense_flags(131072)
    self.collision_mask = 2
    self.collision_kind = 0
    self.no_object_collision = 1
    -- 4096 = 1.0: no speed is lost.
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 0
    self.height = 100
    self.bottom_offset = 50
    self.script_int_a = 0
    self:on_event(part.hatch, event.touched_ground)
    self:spawn(part.fall)
end)

-- Falls faster and faster. An egg that finds no ground within half a second at full speed is gone.
function part.fall(self, s)
    self:stop_script("fall")
    s:set_script_name("fall")
    while self.vel_y < 100 do
        self.vel_y = self.vel_y + 20
        s:wait(1)
    end
    s:wait(15)
    self:remove_self_with_respawn(-1)
    if self.script_int_c == 0 then
        game.chicken_count = game.chicken_count - 1
    end
end

-- The egg reached the ground: it breaks and the chicken takes its place.
function part.hatch(self, s)
    self:stop_script("fall")
    self.vel_y = 0
    self:stop_script("main")
    self:play_sound("bl01", 60)
    game.destroy_billboard(self.billboards)
    self.billboards = 0
    -- Grey splinters: the shell.
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 32, 0), 140, 140, 140)
    -- object_a: the chicken, object_b: the player.
    self.object_a = self:spawn_actor("CHICKEN", "chicken")
    self.object_b = game.player
    -- It starts about 150 degrees away from where the player looks (4096 = a full turn).
    self.object_a.rot_y = 4095 & self.object_b.rot_y + 1700
    -- Whose chicken it is goes on from the egg.
    self.object_a.script_int_c = self.script_int_c
    self:remove_self_with_respawn(-1)
end

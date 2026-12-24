-- Script BOSCDM (OBJ) of the item BOSCDM in PATHS.
-- The last scene of the game in FORT5: Bosc on the piece of floor that is left. It starts the cut scene, lights two
-- glows on a cue, and when the scene is over the game is won. "BOSCDIE" loads and starts this.
-- object_a: the player.
script("BOSCDM", "OBJ", function(self, s)
    game.debug_print("BOSCDIE", " start")
    self.collision_kind = 0
    self.draw_depth_offset = -100
    self.rot_x = 0
    self.rot_y = 3200 -- about 281 degrees
    self.rot_z = 0
    self:replace_sense_flags(65537) -- 0x10001: sees the player, runs the animation
    self:set_anim(0)
    game.controls_locked = 1
    -- The two platforms that take part in the scene ("SHTPLAT", "BOSCPLT").
    while game.find_actor_by_model("HITME") == 0 do
        s:wait(1)
    end
    while game.find_actor_by_model("BIBI2") == 0 do
        s:wait(1)
    end
    s:call(part.play_last_scene)
end)

function part.play_last_scene(self, s)
    local _
    self:on_event(part.on_deflected, event.deflected, 1)
    self.object_a = game.player
    local player_actor = s:with(self.object_a)
    player_actor:on_event(part.win_game, 33) -- event.script_33: the cut scene has ended for this actor
    _ = s:end_with()
    self:set_sense_flags(131072) -- 0x20000: stays when the player is far away
    -- Cut scene 2; Bosc is its actor number 1.
    self:spawn_sibling(at("CANSTRT"), 2, 1, 1)
    while true do
        if self.being_removed ~= 0 then
            game.debug_print("bosc being", " removed")
        end
        s:wait(1)
    end
end

-- Raised during the scene: a yellow and a violet glow at bone 15, with sounds. s[-1]: the billboard.
function part.on_deflected(self, s)
    s:reserve(1)
    self.work_vector_x = 0
    self.work_vector_y = 0
    self.work_vector_z = 0
    self.work_vector_x, self.work_vector_y, self.work_vector_z = self:transform_bone_point(15, self.work_vector_x, self.work_vector_y, self.work_vector_z)
    s[-1] = self:create_billboard(6, self.work_vector_x, self.work_vector_y - 150, self.work_vector_z, 0)
    game.set_billboard_color(s[-1], 200, 200, 40)
    self:spawn_sibling(part.glow, self.work_vector_x, self.work_vector_y - 35, self.work_vector_z, s[-1], 35, 4)
    s[-1] = self:create_billboard(7, self.work_vector_x, self.work_vector_y - 150, self.work_vector_z, 0)
    game.set_billboard_color(s[-1], 150, 50, 190)
    self:spawn_sibling(part.glow, self.work_vector_x, self.work_vector_y - 35, self.work_vector_z, s[-1], 30, 4)
    game.play_global_sound("amfx", 1)
    s:wait(10)
    game.play_global_sound("enrb", 11)
end

-- Runs on the player at the end of the scene.
function part.win_game(self, s)
    game.debug_print("BOSC DEAD ", "END OF GAME")
    game.debug_print("going to FMV", " by setting", " newlevel to -3")
    game.next_level = -3 -- the game is won
end

-- Lets a billboard grow, stay for 100 frames and shrink. Arguments: s[-8], s[-7], s[-6] a place that is not used,
-- s[-5] the billboard, s[-4] its full size, s[-3] how fast: each step is the full size divided by 2 to this power.
-- s[-2]: the step, s[-1]: the size.
function part.glow(self, s)
    s:reserve(8)
    s[-2] = 0
    game.debug_print("GLOW!!")
    while true do
        local size = i32(sar(s[-4], s[-3]) * s[-2])
        local full_size = s[-4]
        s[-1] = size
        s[-2] = s[-2] + 1
        if size >= full_size then
            break
        end
        game.set_billboard_size(s[-5], s[-1])
        s:wait(1)
    end
    s:wait(100)
    while true do
        s[-2] = s[-2] - 1
        if s[-2] == 0 then
            break
        end
        s[-1] = sar(s[-4], s[-3]) * s[-2]
        game.set_billboard_size(s[-5], s[-1])
        s:wait(1)
    end
    game.debug_print("GLOW!!")
    game.destroy_billboard(s[-5])
end

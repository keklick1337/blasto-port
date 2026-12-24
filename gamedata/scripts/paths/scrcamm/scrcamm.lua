-- Script SCRCAMM (OBJ) of the item SCRCAMM in PATHS.
-- The camera of the cut scenes in the levels (item SCRCAM), number 5 of the actors of a scene. The recording of a scene
-- has cues (chardef lists them, for example game.add_cutscene_action(150, 4, 269)); each cue starts on_cutscene_cue,
-- which moves the camera, Blasto or other figures. Several cues can be at work at the same time.
-- The marks are points in the level that belong to the model of this actor.
-- script_int_d: bit 1 it has taken over the camera, 2 it was told where to look, 4 it is used again after the scene
-- (THRONE in FORT5 sets it).
-- script_short_a: speed of a flight, script_short_c: frames of a flight, script_short_d: frames of a turn.
-- shot_code: the mark it is at, or flies to, -1 = none. param_c: not 0 = it leaves the camera alone.
-- object_a: the figure a cue is about. object_b: the player;
-- THRONE waits until it is set.
script("SCRCAMM", "OBJ", function(self, s)
    local _
    s:reserve(1)
    game.debug_print("SCAM ", "init", self:get_mark_count_of_model())
    s[-1] = self:get_mark_count_of_model()
    -- Only writes the places of all marks for the makers of the game. s[-1]: the mark.
    while true do
        local marks_left = s[-1]
        s[-1] = s[-1] - 1
        if marks_left == 0 then
            break
        end
        _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(s[-1])
        game.debug_print("SCAM ", "wp", s[-1], "pos", self.vector_a_x, self.vector_a_y, self.vector_a_z)
    end
    game.set_cutscene_actor(5, self:get_self())
    -- 0x400000: turns to its target sideways and up and down.
    self:replace_sense_flags(4194304)
    -- 4096 = 1.0: no speed is lost.
    self:set_drag(4096, 4096, 4096)
    self:set_gravity(0)
    self:set_body_size(-1, -1, -1)
    self:set_turn_divisor(13)
    self:turn_to_player()
    self.script_short_a = 60
    -- Nothing reads this one.
    self.script_short_b = 1
    self.script_short_c = 30
    self.script_short_d = 30
    self.script_int_d = 0
    self.shot_code = -1
    self.object_b = game.player
    local player = game.player
    self:on_event(part.on_cutscene_cue, event.cutscene_cue, 1)
    return s:ret(player)
end)

-- A cue of the scene was reached. s[-17]: its kind; 5 is for the camera and the figures, others are left alone.
-- s[-16]: what to do and up to three numbers, packed. Unpacked:
-- s[-15]: the action (bits 0 to 4), s[-14]: all the rest as one number, for actions with one number only,
-- s[-13], s[-12], s[-11]: the three numbers, 9 bits each, with a sign.
-- Later s[-13] is mostly the frames that are left, or what is left of a turn, and s[-12] the frames in all.
-- s[-6], s[-5], s[-4]: the mark or figure to go to or look at. s[-3], s[-2], s[-1]: where the movement begins, or for
-- actions with Blasto the place he turns and runs to.
-- Turning the camera, s[-10], s[-9]: pitch and yaw at the end, s[-8], s[-7]: at the start, s[-11]: the short way.
-- Times in cues are counted 150 to the second, those of the game 30. Angles: 4096 = a full turn.
function part.on_cutscene_cue(self, s)
    local _
    s:reserve(17)
    if s[-17] ~= 5 then
        return
    end
    -- 0x20000: stays when the player is far away.
    self:set_sense_flags(131072)
    -- Not used yet in this scene: begins where the camera is now.
    if self.script_int_d & 3 == 0 then
        self:copy_camera_transform()
    end
    s[-15] = s[-16] & 31
    s[-14] = sar(s[-16], 5)
    s[-13] = sar(i32((sar(s[-16], 5) & 511) << 23), 23)
    s[-12] = sar(i32((sar(s[-16], 14) & 511) << 23), 23)
    s[-11] = sar(i32((sar(s[-16], 23) & 511) << 23), 23)
    s[-10] = 0
    s[-9] = 0
    local action = s[-15]
    -- 0: how slowly the camera turns, and how long a turn of the actions 13 and 15 takes.
    if action == 0 then
        self:set_turn_divisor(s[-14])
        self.script_short_d = idiv(i32(s[-14] * 30), 150)
        return
    end
    -- 1: follows a figure with its look from now on. The number is its place among the actors of the scene.
    if action == 1 then
        self:stop_script("LOOKAT")
        s:set_script_name("LOOKAT")
        local found_actor = game.get_cutscene_actor(s[-14])
        s[-13] = found_actor
        if found_actor == 0 then
            game.debug_print("OB ERR!", s[-14], " EMPTY ")
        else
            self:turn_to_actor(s[-13])
        end
        return
    end
    -- 2: turns to a mark.
    if action == 2 then
        game.debug_print("ClookW ", s[-14])
        self:stop_script("LOOKAT")
        s:set_script_name("LOOKAT")
        local mark_count = self:get_mark_count_of_model()
        if mark_count <= s[-14] then
            local marks_in_all = self:get_mark_count_of_model()
            game.debug_print("WP ERR!", s[-14], " max=", marks_in_all)
        else
            self.script_int_d = self.script_int_d | 2
            _, s[-6], s[-5], s[-4] = self:get_mark_of_model(s[-14])
            self:turn_to_point(s[-6], s[-5], s[-4])
        end
        return
    end
    -- 13: turns evenly to a mark within script_short_d frames, seen from the mark the camera is at or flies to.
    if action == 13 then
        self:stop_script("LOOKAT")
        s:set_script_name("LOOKAT")
        local mark_count = self:get_mark_count_of_model()
        if mark_count <= s[-14] then
            local marks_in_all = self:get_mark_count_of_model()
            game.debug_print("WP ERR!", s[-14], " max=", marks_in_all)
        else
            self.script_int_d = self.script_int_d | 2
            self:turn_to_yaw(self.rot_x, self.rot_y)
            _, s[-6], s[-5], s[-4] = self:get_mark_of_model(s[-14])
            -- From the place of the camera when it is at no mark.
            if -1 >= self.shot_code then
                s[-3] = self.pos_x
                s[-2] = self.pos_y
                s[-1] = self.pos_z
            else
                _, s[-3], s[-2], s[-1] = self:get_mark_of_model(self.shot_code)
            end
            game.debug_print("flat", self.shot_code)
            game.debug_print("Pxyz1 ", s[-6], s[-5], s[-4])
            game.debug_print("Pxyz2 ", s[-3], s[-2], s[-1])
            -- Place minus target, on top of the values: until s:pop(3) all numbers in s[...] are 3 farther, so the
            -- angles come into s[-10] and s[-9]. The frames it gives are not used, script_short_d follows.
            local to_target_z = i32(s[-1] - s[-4])
            s:push(s[-3] - s[-6], s[-2] - s[-5], to_target_z)
            local frames_needed
            frames_needed, s[-13], s[-12], s[-15] = self:vector_to_angles(s[-3], s[-2], s[-1], self.script_short_d)
            local frames_or_z = frames_needed or to_target_z
            s:pop(3)
            s[-13] = frames_or_z
            -- The game must not turn it meanwhile.
            self:clear_sense_flags(4194304)
            local turn_frames = self.script_short_d
            s[-13] = self.script_short_d
            s[-12] = turn_frames
            if turn_frames ~= 0 then
                s[-8] = self.rot_x
                s[-11] = game.ring_difference(s[-8], s[-10], 4096)
                -- Over the point where 4095 becomes 0: a full turn more or less, so that the way is short.
                if s[-11] > 0 and s[-8] > s[-10] then
                    s[-10] = s[-10] + 4096
                end
                if s[-11] < 0 and s[-8] < s[-10] then
                    s[-10] = s[-10] - 4096
                end
                game.debug_print("flat ax", s[-8], s[-10], ":", s[-11])
                s[-7] = self.rot_y
                s[-11] = game.ring_difference(s[-7], s[-9], 4096)
                if s[-11] > 0 and s[-7] > s[-9] then
                    s[-9] = s[-9] + 4096
                end
                if s[-11] < 0 and s[-7] < s[-9] then
                    s[-9] = s[-9] - 4096
                end
                game.debug_print("flat ay", s[-7], s[-9], ":", s[-11])
                while s[-13] ~= 0 do
                    self.rot_x = idiv(i32(s[-8] * s[-13]), s[-12]) + idiv(i32(s[-10] * i32(s[-12] - s[-13])), s[-12]) & 4095
                    self.rot_y = idiv(i32(s[-7] * s[-13]), s[-12]) + idiv(i32(s[-9] * i32(s[-12] - s[-13])), s[-12]) & 4095
                    self:turn_to_yaw(self.rot_x, self.rot_y)
                    s[-13] = s[-13] - 1
                    game.debug_print_value("an", s[-8], s[-10], self.rot_x, s[-13])
                    s:wait(1)
                end
            end
            local final_pitch = s[-10] & 4095
            self.rot_x = final_pitch
            local turned_pitch = final_pitch
            local final_yaw = s[-9] & 4095
            self.rot_y = final_yaw
            self:turn_to_yaw(turned_pitch, final_yaw)
            self:set_turn_divisor(8)
            self:set_sense_flags(4194304)
        end
        game.debug_print("waittimedoneF", s[-13], s[-12], self.script_short_d)
        return
    end
    -- 15: the same as 13, but to where a figure stands now.
    if action == 15 then
        self:stop_script("LOOKAT")
        s:set_script_name("LOOKAT")
        local mark_count = self:get_mark_count_of_model()
        if mark_count <= s[-14] then
            local marks_in_all = self:get_mark_count_of_model()
            game.debug_print("WP ERR!", s[-14], " max=", marks_in_all)
        else
            self.script_int_d = self.script_int_d | 2
            self:turn_to_yaw(self.rot_x, self.rot_y)
            local found_actor = game.get_cutscene_actor(s[-14])
            self.object_a = found_actor
            if found_actor == 0 then
                game.debug_print("OB ERR!", s[-14], " EMPTY ")
            else
                s[-6] = self.object_a.pos_x
                s[-5] = self.object_a.pos_y
                s[-4] = self.object_a.pos_z
            end
            -- From the place of the camera when it is at no mark.
            if -1 >= self.shot_code then
                s[-3] = self.pos_x
                s[-2] = self.pos_y
                s[-1] = self.pos_z
            else
                _, s[-3], s[-2], s[-1] = self:get_mark_of_model(self.shot_code)
            end
            -- Place minus target, on top of the values: until s:pop(3) all numbers in s[...] are 3 farther, so the
            -- angles come into s[-10] and s[-9]. The frames it gives are not used, script_short_d follows.
            local to_target_z = i32(s[-1] - s[-4])
            s:push(s[-3] - s[-6], s[-2] - s[-5], to_target_z)
            local frames_needed
            frames_needed, s[-13], s[-12], s[-15] = self:vector_to_angles(s[-3], s[-2], s[-1], self.script_short_d)
            local frames_or_z = frames_needed or to_target_z
            s:pop(3)
            s[-13] = frames_or_z
            -- The game must not turn it meanwhile.
            self:clear_sense_flags(4194304)
            local turn_frames = self.script_short_d
            s[-13] = self.script_short_d
            s[-12] = turn_frames
            if turn_frames ~= 0 then
                s[-11] = game.ring_difference(self.rot_x, s[-10], 4096)
                s[-8] = self.rot_x
                -- As in 13, but where the angle grows over that point the start is raised and not the end: the camera
                -- then goes almost two turns the other way round. Looks like a mistake of the original.
                if s[-11] > 0 and s[-10] < s[-8] then
                    s[-8] = s[-8] + 4096
                end
                if s[-11] < 0 and s[-10] > s[-8] then
                    s[-10] = s[-10] - 4096
                end
                game.debug_print("flat ax", s[-8], s[-10], ":", s[-11])
                s[-11] = game.ring_difference(self.rot_y, s[-9], 4096)
                s[-7] = self.rot_y
                if s[-11] > 0 and s[-9] < s[-7] then
                    s[-7] = s[-7] + 4096
                end
                if s[-11] < 0 and s[-9] > s[-7] then
                    s[-9] = s[-9] - 4096
                end
                game.debug_print("flat ay", s[-7], s[-9], ":", s[-11])
                while s[-13] ~= 0 do
                    self.rot_x = idiv(i32(s[-8] * s[-13]), s[-12]) + idiv(i32(s[-10] * i32(s[-12] - s[-13])), s[-12]) & 4095
                    self.rot_y = idiv(i32(s[-7] * s[-13]), s[-12]) + idiv(i32(s[-9] * i32(s[-12] - s[-13])), s[-12]) & 4095
                    self:turn_to_yaw(self.rot_x, self.rot_y)
                    s[-13] = s[-13] - 1
                    s:wait(1)
                end
            end
            local final_pitch = s[-10] & 4095
            self.rot_x = final_pitch
            local turned_pitch = final_pitch
            local final_yaw = s[-9] & 4095
            self.rot_y = final_yaw
            self:turn_to_yaw(turned_pitch, final_yaw)
            self:set_turn_divisor(8)
            self:set_sense_flags(4194304)
        end
        game.debug_print("waittimedoneFO", s[-13], s[-12], self.script_short_d)
        return
    end
    -- 14: flies evenly to a mark within script_short_c frames.
    if action == 14 then
        self:stop_script("MOVETO")
        s:set_script_name("MOVETO")
        local mark_count = self:get_mark_count_of_model()
        if mark_count <= s[-14] then
            local marks_in_all = self:get_mark_count_of_model()
            game.debug_print("WP ERR!", s[-14], " max=", marks_in_all)
        else
            if self.script_int_d & 1 == 0 then
                if self.param_c == 0 then
                    self:take_over_camera()
                end
                self.collision_mask = 0
                self.script_int_d = self.script_int_d | 1
            end
            -- If it was still on its way: at once to where that way ends.
            if self.shot_code ~= -1 then
                _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(self.shot_code)
            end
            self.shot_code = s[-14]
            _, s[-6], s[-5], s[-4] = self:get_mark_of_model(s[-14])
            s[-3] = self.pos_x
            s[-2] = self.pos_y
            s[-1] = self.pos_z
            self:set_drag(4096, 4096, 4096)
            local flight_frames = self.script_short_c
            s[-12] = self.script_short_c
            local frames_left = i32(flight_frames - 1)
            s[-13] = frames_left
            if frames_left > 0 then
                while s[-13] ~= 0 do
                    self.pos_x = idiv(i32(s[-3] * s[-13]), s[-12]) + idiv(i32(s[-6] * i32(s[-12] - s[-13])), s[-12])
                    self.pos_y = idiv(i32(s[-2] * s[-13]), s[-12]) + idiv(i32(s[-5] * i32(s[-12] - s[-13])), s[-12])
                    self.pos_z = idiv(i32(s[-1] * s[-13]), s[-12]) + idiv(i32(s[-4] * i32(s[-12] - s[-13])), s[-12])
                    s[-13] = s[-13] - 1
                    s:wait(1)
                end
            end
            _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(s[-14])
            self.vel_x = 0
            self.vel_y = 0
            self.vel_z = 0
            self:set_drag(2048, 2048, 2048)
        end
        game.debug_print("CmoveWFF ", s[-14])
        return
    end
    -- 3: flies to a mark with the speed script_short_a; from 2000 on it is there at once.
    if action == 3 then
        self:stop_script("MOVETO")
        s:set_script_name("MOVETO")
        local mark_count = self:get_mark_count_of_model()
        if mark_count <= s[-14] then
            local marks_in_all = self:get_mark_count_of_model()
            game.debug_print("WP ERR!", s[-14], " max=", marks_in_all)
        else
            if self.script_int_d & 1 == 0 then
                if self.param_c == 0 then
                    self:take_over_camera()
                end
                self.collision_mask = 0
                self.script_int_d = self.script_int_d | 1
            end
            -- If it was still on its way: at once to where that way ends.
            if self.shot_code ~= -1 then
                _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(self.shot_code)
            end
            self.shot_code = s[-14]
            if self.script_short_a < 2000 then
                _, s[-6], s[-5], s[-4] = self:get_mark_of_model(s[-14])
                self.vel_x = 0
                self.vel_y = 0
                self.vel_z = 0
                self:set_drag(4096, 4096, 4096)
                s:wait(self:push_toward_point(s[-6], s[-5], s[-4], self.script_short_a))
                _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(s[-14])
                self.vel_x = 0
                self.vel_y = 0
                self.vel_z = 0
                self:set_drag(2048, 2048, 2048)
            else
                self.vel_x = 0
                self.vel_y = 0
                self.vel_z = 0
                _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(s[-14])
            end
        end
        game.debug_print("CmoveWF ", s[-14])
        return
    end
    -- 4: speed (for 3) or duration (for 14) of the next flights.
    if action == 4 then
        self.script_short_a = s[-14]
        self.script_short_c = idiv(i32(s[-14] * 30), 150)
        return
    end
    -- 5: Blasto wags his head as if he spoke (event speech_state, script talking), two times for each second.
    if action == 5 then
        local half_seconds = idiv(i32(s[-14] * 2), 150)
        local player = s:with(self.object_b)
        player:raise_event(41, half_seconds)
        player = s:end_with()
        return
    end
    -- 6 and 20: Blasto runs to mark 0 and turns to mark 1, see the end. With 6 he slides to a stop (s[-10] = 1).
    if action ~= 6 then
        if action ~= 20 then
            -- 7: Blasto fires his pistol (1) from bone 32.
            if action == 7 then
                game.debug_print("Cshoot ", s[-14])
                local player = s:with(self.object_b)
                player:fire_shot_from_bone(32, 1)
                player = s:end_with()
                return
            end
            -- 8 and 9: Blasto turns to a mark, with 9 he also runs there. The code is behind the other actions.
            if action ~= 8 then
                if action ~= 9 then
                    -- 11 and 12: Blasto turns to a figure, with 12 he also runs there. The code is below, too.
                    if action ~= 11 then
                        if action ~= 12 then
                            -- 10: sends an event to a figure: 0 = killed (2), 1 to 6 = the events 30 to 35.
                            if action == 10 then
                                game.debug_print("Ccontr ", s[-13], s[-12])
                                self.object_a = game.get_cutscene_actor(s[-13])
                                local control = s[-12]
                                if control == 0 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(2)
                                    figure = s:end_with()
                                elseif control == 1 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(30)
                                    figure = s:end_with()
                                elseif control == 2 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(31)
                                    figure = s:end_with()
                                elseif control == 3 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(32)
                                    figure = s:end_with()
                                elseif control == 4 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(33)
                                    figure = s:end_with()
                                elseif control == 5 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(34)
                                    figure = s:end_with()
                                elseif control == 6 then
                                    local figure = s:with(self.object_a)
                                    figure:raise_event(35)
                                    figure = s:end_with()
                                end
                                return
                            end
                            -- 17: a figure turns to another one.
                            if action == 17 then
                                local found_actor = game.get_cutscene_actor(s[-13])
                                self.object_a = found_actor
                                if found_actor == 0 then
                                    game.debug_print("OB1 ERR!", s[-14], " EMPTY ")
                                else
                                    local other_actor = game.get_cutscene_actor(s[-12])
                                    s[-12] = other_actor
                                    if other_actor == 0 then
                                        game.debug_print("OB2 ERR!", s[-14], " EMPTY ")
                                    else
                                        local target_actor = s[-12]
                                        local figure = s:with(self.object_a)
                                        figure:turn_to_actor(target_actor)
                                        figure = s:end_with()
                                    end
                                end
                                return
                            end
                            -- 16: a figure turns to a mark.
                            if action == 16 then
                                local found_actor = game.get_cutscene_actor(s[-13])
                                self.object_a = found_actor
                                if found_actor == 0 then
                                    game.debug_print("OB ERR!", s[-13], " EMPTY ")
                                else
                                    local mark_count = self:get_mark_count_of_model()
                                    if mark_count <= s[-12] then
                                        local marks_in_all = self:get_mark_count_of_model()
                                        game.debug_print("WP ERR!", s[-12], " max=", marks_in_all)
                                    else
                                        self.script_int_d = self.script_int_d | 2
                                        -- The mark is s[-12]. s[-14] holds both numbers in one, which looks like a
                                        -- mistake of the original.
                                        _, s[-6], s[-5], s[-4] = self:get_mark_of_model(s[-14])
                                        game.debug_print("Pxyz ", s[-6], s[-5], s[-4])
                                        local mark_x = s[-6]
                                        local mark_y = s[-5]
                                        local mark_z = s[-4]
                                        local figure = s:with(self.object_a)
                                        figure:turn_to_point(mark_x, mark_y, mark_z)
                                        figure = s:end_with()
                                    end
                                end
                                return
                            end
                            -- 18: a figure moves its lips for 10 frames times the second number and ends with the
                            -- picture s[-11]. Its pictures are 64 pixels wide.
                            if action == 18 then
                                local found_actor = game.get_cutscene_actor(s[-13])
                                self.object_a = found_actor
                                if found_actor ~= 0 then
                                    local lip_frames = i32(s[-12] * 10)
                                    local last_picture = s[-11]
                                    local figure = s:with(self.object_a)
                                    figure:spawn_sibling("lipsync", 0, 64, lip_frames, last_picture)
                                    figure = s:end_with()
                                end
                                return
                            end
                            -- 19: the same with pictures of 32 pixels.
                            if action == 19 then
                                local found_actor = game.get_cutscene_actor(s[-13])
                                self.object_a = found_actor
                                if found_actor ~= 0 then
                                    local lip_frames = i32(s[-12] * 10)
                                    local last_picture = s[-11]
                                    local figure = s:with(self.object_a)
                                    figure:spawn_sibling("lipsync", 0, 32, lip_frames, last_picture)
                                    figure = s:end_with()
                                end
                                return
                            end
                            -- 21: sets a switch of the level, the shared value SWITCH.
                            if action == 21 then
                                game.debug_print("Cswitch ", s[-13], s[-12])
                                local exists
                                exists, s[-10] = self:get_shared_value("SWITCH", s[-13])
                                if exists ~= 0 then
                                    self:set_shared_value("SWITCH", s[-13], s[-12])
                                else
                                    self:create_shared_value("SWITCH", s[-13], s[-12])
                                end
                                return
                            end
                            -- 31: the end marker of the scene (65535). Nothing else is known here.
                            if action ~= 31 then
                                return
                            end
                            game.debug_print("Cam ", "DONE!")
                            self.object_b = game.player
                            local player = s:with(self.object_b)
                            -- 33: the scene is over for him (script scrplay).
                            player:raise_event(33)
                            player = s:end_with()
                            -- 0x8000: guns of enemies fail near him; no more.
                            self.object_b.flags = self.object_b.flags & -32769
                            self.collision_mask = 129
                            self:remove_trigger(event.cutscene_cue, part.on_cutscene_cue)
                            -- Gone for good; or, with 4, gives the camera back and waits for the next scene.
                            if self.script_int_d & 4 == 0 then
                                self:remove_self_with_respawn(-1)
                            else
                                self:clear_sense_flags(131072)
                                game.release_camera(0)
                                s:call(at("SCRCAMM"))
                            end
                            return
                        end
                    end
                    -- 11 and 12. The height is that of the camera, not of the figure.
                    self.object_a = game.get_cutscene_actor(s[-14])
                    s[-3] = self.object_a.pos_x
                    s[-1] = self.object_a.pos_z
                    s[-2] = self.pos_y
                    -- Turns by 1/8 of the rest in each frame. With 12 it also ends within 1000 (squared: 1000000).
                    s[-13] = -1
                    while s[-13] ~= 0 do
                        local goal_x = s[-3]
                        local goal_z = s[-1]
                        local player = s:with(self.object_b)
                        local yaw_to_goal = player:angle_from_point(goal_x, goal_z)
                        player = s:end_with()
                        s[-13] = idiv(game.ring_difference(self.object_b.rot_y, yaw_to_goal, 4096), 8)
                        self.object_b.rot_y = self.object_b.rot_y + s[-13]
                        if s[-15] == 12 then
                            goal_x = s[-3]
                            local goal_y = s[-2]
                            goal_z = s[-1]
                            player = s:with(self.object_b)
                            local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
                            player = s:end_with()
                            if distance_to_goal < 1000000 then
                                s[-13] = 0
                            end
                        end
                        s:wait(1)
                    end
                    local goal_x = s[-3]
                    local goal_z = s[-1]
                    local player = s:with(self.object_b)
                    local yaw_to_goal = player:angle_from_point(goal_x, goal_z)
                    player = s:end_with()
                    self.object_b.rot_y = yaw_to_goal
                    -- 12: runs (animation 1) until 1000 are left, then stands (0).
                    if s[-15] == 12 then
                        player = s:with(self.object_b)
                        player:restart_anim(1)
                        player = s:end_with()
                        while true do
                            goal_x = s[-3]
                            local goal_y = s[-2]
                            goal_z = s[-1]
                            player = s:with(self.object_b)
                            local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
                            player = s:end_with()
                            if 1000000 >= distance_to_goal then
                                break
                            end
                            s:wait(1)
                        end
                        player = s:with(self.object_b)
                        player:set_anim(0)
                        player = s:end_with()
                    end
                    return
                end
            end
            -- 8 and 9: the same with a mark.
            _, s[-3], s[-2], s[-1] = self:get_mark_of_model(s[-14])
            s[-13] = -1
            while s[-13] ~= 0 do
                local goal_x = s[-3]
                local goal_z = s[-1]
                local player = s:with(self.object_b)
                local yaw_to_goal = player:angle_from_point(goal_x, goal_z)
                player = s:end_with()
                s[-13] = idiv(game.ring_difference(self.object_b.rot_y, yaw_to_goal, 4096), 8)
                self.object_b.rot_y = self.object_b.rot_y + s[-13] & 4095
                if s[-15] == 9 then
                    goal_x = s[-3]
                    local goal_y = s[-2]
                    goal_z = s[-1]
                    player = s:with(self.object_b)
                    local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
                    player = s:end_with()
                    if distance_to_goal < 1000000 then
                        s[-13] = 0
                    end
                end
                s:wait(1)
            end
            local goal_x = s[-3]
            local goal_z = s[-1]
            local player = s:with(self.object_b)
            local yaw_to_goal = player:angle_from_point(goal_x, goal_z)
            player = s:end_with()
            self.object_b.rot_y = yaw_to_goal
            -- 9: runs until 1000 are left, then stands.
            if s[-15] == 9 then
                player = s:with(self.object_b)
                player:restart_anim(1)
                player = s:end_with()
                while true do
                    goal_x = s[-3]
                    local goal_y = s[-2]
                    goal_z = s[-1]
                    player = s:with(self.object_b)
                    local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
                    player = s:end_with()
                    if 1000000 >= distance_to_goal then
                        break
                    end
                    s:wait(1)
                end
                player = s:with(self.object_b)
                player:set_anim(0)
                player = s:end_with()
            end
            return
        end
    else
        s[-10] = 1
    end
    -- 6 and 20.
    game.debug_print("CplayWS ", s[-14])
    if self:get_mark_count_of_model() == 0 then
        local player = s:with(self.object_b)
        player:set_anim(0)
        player = s:end_with()
        -- There are no marks: he turns to the zero point of the level, which can hardly be meant, until he is done or
        -- within 1500 (squared: 2250000) of it.
        s[-13] = -1
        while s[-13] ~= 0 do
            local goal_x = s[-3]
            local goal_z = s[-1]
            player = s:with(self.object_b)
            local yaw_to_goal = player:angle_from_point(goal_x, goal_z)
            player = s:end_with()
            s[-13] = idiv(game.ring_difference(self.object_b.rot_y, yaw_to_goal, 4096), 8)
            self.object_b.rot_y = self.object_b.rot_y + s[-13] & 4095
            goal_x = s[-3]
            local goal_y = s[-2]
            goal_z = s[-1]
            player = s:with(self.object_b)
            local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
            player = s:end_with()
            if distance_to_goal < 2250000 then
                s[-13] = 0
            end
            s:wait(1)
        end
        player = s:with(self.object_b)
        player:set_anim(0)
        player = s:end_with()
        return
    end
    _, s[-3], s[-2], s[-1] = self:get_mark_of_model(0)
    local goal_x = s[-3]
    local goal_z = s[-1]
    local player = s:with(self.object_b)
    local yaw_to_goal = player:angle_from_point(goal_x, goal_z)
    player = s:end_with()
    game.debug_print("CplayW1 AY ", yaw_to_goal, "from", self.object_b.rot_y)
    game.debug_print("CplayW2 POS", s[-3], s[-1], "from", self.object_b.pos_x, self.object_b.pos_z)
    -- Turns to mark 0, by a quarter of the rest in each frame. In the first 6 frames he is held where he is.
    s[-13] = -1
    s[-12] = 6
    while s[-13] ~= 0 do
        if s[-12] ~= 0 then
            s[-12] = s[-12] - 1
            self.object_b.pos_x = self.object_b.prev_pos_x
            self.object_b.pos_z = self.object_b.prev_pos_z
        end
        goal_x = s[-3]
        goal_z = s[-1]
        player = s:with(self.object_b)
        yaw_to_goal = player:angle_from_point(goal_x, goal_z)
        player = s:end_with()
        s[-13] = idiv(game.ring_difference(self.object_b.rot_y, yaw_to_goal, 4096), 4)
        self.object_b.rot_y = self.object_b.rot_y + s[-13] & 4095
        goal_x = s[-3]
        local goal_y = s[-2]
        goal_z = s[-1]
        player = s:with(self.object_b)
        local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
        player = s:end_with()
        if distance_to_goal < 1000000 then
            s[-13] = 0
        end
        s:wait(1)
    end
    player = s:with(self.object_b)
    player:restart_anim(1)
    player = s:end_with()
    game.debug_print("CplayW3 ", s[-14])
    -- Runs (animation 1) until 1000 (squared: 1000000) are left.
    while true do
        goal_x = s[-3]
        local goal_y = s[-2]
        goal_z = s[-1]
        player = s:with(self.object_b)
        local distance_to_goal = player:distance_squared_to_point(goal_x, goal_y, goal_z)
        player = s:end_with()
        if 1000000 >= distance_to_goal then
            break
        end
        s:wait(1)
    end
    if s[-10] ~= 0 then
        -- The rest of the way within 15 frames, his animation slower and slower.
        s:take_signal()
        self:spawn_child(part.slide_player, s[-3], s[-2], s[-1], 15, 1)
        s:wait_signal()
    end
    player = s:with(self.object_b)
    player:set_anim(0)
    player = s:end_with()
    _, s[-3], s[-2], s[-1] = self:get_mark_of_model(1)
    game.debug_print("CplayW4 ", s[-3], s[-2], s[-1])
    -- Turns to mark 1. The last part of the turn, and any turn to the other side (s[-13] below 0), is done at once.
    s[-13] = -1
    while s[-13] ~= 0 do
        goal_x = s[-3]
        goal_z = s[-1]
        player = s:with(self.object_b)
        yaw_to_goal = player:angle_from_point(goal_x, goal_z)
        player = s:end_with()
        s[-13] = idiv(game.ring_difference(self.object_b.rot_y, yaw_to_goal, 4096), 8)
        if s[-13] >= 100 then
            self.object_b.rot_y = self.object_b.rot_y + s[-13]
            s:wait(1)
        else
            goal_x = s[-3]
            goal_z = s[-1]
            player = s:with(self.object_b)
            yaw_to_goal = player:angle_from_point(goal_x, goal_z)
            player = s:end_with()
            self.object_b.rot_y = yaw_to_goal
            s[-13] = 0
        end
    end
end

-- Moves the player evenly to a point, whatever is in the way, and signals the script that waits for it.
-- s[-9], s[-8], s[-7]: the point. s[-6]: how many frames. s[-5]: 1 = his animation gets slower meanwhile.
-- s[-4]: frames so far. s[-3] is not used. s[-2]: the usual speed of his animation, s[-1]: the present one.
-- vector_a: where he starts, vector_b: the point.
function part.slide_player(self, s)
    s:reserve(9)
    s[-3] = 1
    local keeps_anim_speed = s[-5] == 0
    s:hold(self.object_a)
    -- Without slowing down object_a would not be the player, and the way would start at another figure. The only caller
    -- asks for slowing down.
    if not keeps_anim_speed then
        self.object_a = game.player
        -- The speed can only be read by setting it: 0 for a moment.
        local player = s:with(self.object_a)
        local anim_speed = player:exchange_character_anim_speed(0, 0)
        player = s:end_with()
        s[-1] = anim_speed
        s[-2] = anim_speed
    end
    self.vector_a_x = self.object_a.pos_x
    self.vector_a_y = self.object_a.pos_y
    self.vector_a_z = self.object_a.pos_z
    self.object_a = s:take()
    self.vector_b_x = s[-9]
    self.vector_b_y = s[-8]
    self.vector_b_z = s[-7]
    s[-4] = 0
    while true do
        local still_moving = b2i(s[-4] < s[-6])
        s[-4] = s[-4] + 1
        if still_moving == 0 then
            break
        end
        local kept_object = self.object_a
        self.object_a = game.player
        self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z = game.interpolate_vector(self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z, s[-4], s[-6])
        self.object_a.vel_x = 0
        self.object_a.vel_y = 0
        self.object_a.vel_z = 0
        local same_anim_speed = s[-5] == 0
        s:hold(kept_object)
        if not same_anim_speed then
            -- 3900 of 4096: 5 percent less in each frame.
            s[-1] = idiv(i32(s[-1] * 3900), 4096)
            local slower_speed = s[-1]
            local player = s:with(self.object_a)
            player:exchange_character_anim_speed(0, slower_speed)
            player = s:end_with()
        end
        self.object_a = s:take()
        s:wait(1)
    end
    if s[-5] ~= 0 then
        local kept_object = self.object_a
        self.object_a = game.player
        local usual_speed = s[-2]
        s:hold(kept_object)
        local player = s:with(self.object_a)
        player:exchange_character_anim_speed(0, usual_speed)
        player = s:end_with()
        self.object_a = s:take()
    end
    s:signal_parent_script()
end

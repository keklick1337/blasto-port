-- Script fan (OBJ) of the item CITY1 in MATT.
-- One of the big fans in the tunnels of Alienville. FANX and FANZ start it. While it turns it sucks everybody on one
-- side into its blades and blows them away on the other; from time to time it stops for a few seconds, and one can
-- walk through.
-- script_int_a: how fast it turns, in angle units per frame, and how strong the wind is (325 = full).
-- script_int_b: 0 = turns about the z axis, 1 = about the x axis.
script("fan", "OBJ", function(self, s)
    -- s[-1]: how many ticks it stands still.
    s:reserve(1)
    self.ignore_platform = 1
    self.flags = self.flags | 256 -- 0x100: purpose unknown
    self:spawn(part.blow)
    self:spawn(part.start_sound)
    self:spawn(part.turn_blades)
    self.script_int_a = 325
    while true do
        -- Full speed for 80 to 129 ticks, then it runs down.
        s:wait(80 + game.random(50))
        while self.script_int_a > 0 do
            self.script_int_a = self.script_int_a - 10
            s:wait(1)
        end
        -- It stands: now its blades are solid. After 3 to 4 seconds it starts again.
        self.no_object_collision = 0
        s[-1] = 90 + game.random(30)
        s:wait(s[-1])
        while self.script_int_a < 325 do
            self.script_int_a = self.script_int_a + 20
            if 81 < self.script_int_a then
                self.no_object_collision = 1
            end
            s:wait(1)
        end
    end
end)

-- Turns the blades about their axis, all the time.
function part.turn_blades(self, s)
    if self.script_int_b == 0 then
        while true do
            self.rot_z = self.rot_z + self.script_int_a
            s:wait(1)
        end
    else
        while true do
            self.rot_x = self.rot_x + self.script_int_a
            s:wait(1)
        end
    end
end

-- Works out how far the wind reaches, then lets the game do the wind, the sound and the deadly blades in every tick.
-- vector_a: end of the side that sucks, vector_b: end of the side that blows, each 2500 from the fan along its axis.
function part.blow(self, s)
    self.vector_a_x = 0
    self.vector_a_y = 0
    self.vector_a_z = 0
    if self.script_int_b == 0 then
        self.vector_a_z = 2500
        self.vector_b_z = -2500
    else
        self.vector_a_x = 2500
        self.vector_b_x = -2500
    end
    -- From the fan's own directions to points in the world.
    self.vector_a_x, self.vector_a_y, self.vector_a_z = self:local_to_world(self.vector_a_x, self.vector_a_y, self.vector_a_z, 1)
    self.vector_b_x, self.vector_b_y, self.vector_b_z = self:local_to_world(self.vector_b_x, self.vector_b_y, self.vector_b_z, 1)
    while true do
        self:update_fan()
        s:wait(1)
    end
end

-- Starts the hum. 2112 is the id under which update_fan finds the sound to change its volume and pitch.
function part.start_sound(self, s)
    self:start_loop_sound("am01", 35, 2112)
end

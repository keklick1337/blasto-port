-- Script babview (OBJ) of the item BABES in DYLAN.
-- The gallery VIEW BABES of the title menu (level BABES): the babes stand in a half circle before the camera and dance.
-- This script sets up the camera, loads all babe models once and then shows the first ones with "loadbab".
-- object_a: the camera.
script("babview", "OBJ", function(self, s)
    s:wait(30)
    self.object_a = game.camera
    self.object_a.collision_mask = 0 -- the camera goes through everything
    self:spawn(part.draw_help)
    self.pos_y = self.pos_y - 1500
    game.set_camera_offsets(150, 0, -1000, 0, -1610)
    self.object_a.rot_x = self.object_a.rot_x + 512
    -- First round: "loadbab" with 0 loads the eight models one after the other. BABEH is the last of them.
    self:spawn("loadbab", 0)
    repeat
        s:wait(1)
    until game.find_actor_by_model("BABEH") ~= 0
    -- Second round: with 1 it puts five babes up, from number 0 on.
    self:set_shared_value("babenum", 0, 0)
    self:spawn("loadbab", 1)
end)

-- Writes the help for the buttons in every frame. The signs # and \ stand for buttons of the pad: \ is the circle,
-- which starts the grinding in "dobabe"; nothing in the scripts of this item answers to START and #.
function part.draw_help(self, s)
    while true do
        game.draw_text(128, 188, 6000, "PRESS START ", "TO EXIT")
        game.draw_text(128, 200, 6000, "# TO SWAP ", "DISCO MODE")
        game.draw_text(128, 212, 6000, "X TO BUMP")
        game.draw_text(384, 188, 6000, "L1/R1 ", "TO CHANGE BABE")
        game.draw_text(384, 200, 6000, "LEFT/", "RIGHT TO ROTATE")
        game.draw_text(384, 212, 6000, "\\ TO GRIND")
        s:wait(1)
    end
end

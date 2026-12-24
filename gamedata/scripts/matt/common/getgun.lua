-- Script getGun (OBJ) of the item COMMON in MATT.
-- Puts the model of a weapon into the player's hand in place of the one he held. The game starts it when he picks one
-- up.
-- s[-1]: number of the weapon: 0 none, 1 pistol, 2 rapid gun, 3 flame thrower, 4 heat seeker, 5 xenomatic (lets
-- a small helper appear), 6 freezer, 7 nuke, 8 mega cannon.
-- object_a: the new model. The script "blasgun" fixes it to the hand; the numbers behind it have no effect (5133639
-- are the letters "GUN"). rot_x -1024 is a quarter turn, the shifts let each model lie well in the hand.
script("getGun", "OBJ", function(self, s)
    local _
    s:reserve(1)
    self:load_weapon_textures(s[-1])
    local weapon = s[-1]
    if weapon == 0 then
        if self.gun ~= 0 then
            local old_gun = s:with(self.gun)
            old_gun:remove_self()
            _ = s:end_with()
        end
        self.gun = 0
    elseif weapon ~= 1 then
        if weapon == 3 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("FLAME", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 70
            self.object_a.pos_z = 50
        elseif weapon == 5 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("INSTA", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 100
            self.object_a.pos_z = 30
        elseif weapon == 7 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("NUKE1", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 40
            self.object_a.pos_z = 20
            -- The rocket itself is a model of its own that sticks in the launcher. 5524546 are the letters "BLT".
            local launcher = s:with(self.object_a)
            local rocket = launcher:spawn_attached_actor("NUKE2", "nothing", 5524546)
            _ = s:end_with()
            self.object_a = rocket
            self.object_a.pos_y = -20
            self.object_a.no_object_collision = 1
        elseif weapon == 8 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("MEGA", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 70
            self.object_a.pos_z = 40
        elseif weapon == 4 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("HEAT", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 65
            self.object_a.pos_z = 65
        elseif weapon == 6 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("FREEZE", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 65
            self.object_a.pos_z = 65
        elseif weapon == 2 then
            if self.gun ~= 0 then
                local old_gun = s:with(self.gun)
                old_gun:remove_self()
                _ = s:end_with()
            end
            self.gun = 0
            self.object_a = self:spawn_attached_actor("RAPID", "blasgun", 5133639)
            self.object_a.rot_x = -1024
            self.object_a.pos_y = 115
            self.object_a.pos_z = -10
        end
    else
        -- The pistol, which also takes the old model away.
        s:call(at("addgun"))
    end
end)

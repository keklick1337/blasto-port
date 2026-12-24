-- Script loadbab (OBJ) of the item BABES in DYLAN.
-- Loads the models of the gallery VIEW BABES and puts the babes up. The argument says which of the two:
-- 0 = load all eight models, one after the other; 1 = show five babes from number "babenum" on.
-- The models BABE, BABEB, BABEC to BABEH are the numbers 0 to 7.
-- s[-2]: the argument, s[-1]: the shared value "babenum".
script("loadbab", "OBJ", function(self, s)
    local found
    s:reserve(2)
    if s[-2] ~= 0 then
        self:on_event(part.show_babes, event.model_loaded)
        game.play_babe_comment(1) -- Blasto sees a babe
    else
        self:on_event(part.keep_model_and_load_next, event.model_loaded)
    end
    found, s[-1] = self:get_shared_value("babenum", 0)
    if found == 0 then
        s[-1] = 0
        self:create_shared_value("babenum", 0, 0)
    end
    local babe_number = s[-1]
    if babe_number ~= 0 then
        if babe_number ~= 1 then
            if babe_number ~= 2 then
                if babe_number ~= 3 then
                    if babe_number ~= 4 then
                        if babe_number ~= 5 then
                            if babe_number ~= 6 then
                                if babe_number == 7 then
                                    self:request_model("BABEH", 0)
                                end
                            else
                                self:request_model("BABEG", 0)
                            end
                        else
                            self:request_model("BABEF", 0)
                        end
                    else
                        self:request_model("BABEE", 0)
                    end
                else
                    self:request_model("BABED", 0)
                end
            else
                self:request_model("BABEC", 0)
            end
        else
            self:request_model("BABEB", 0)
        end
    else
        self:request_model("BABE", 0)
    end
    return s:ret(babe_number)
end)

-- First round: the model is there. A hidden actor keeps it, then this script starts itself again for the next number.
-- s[-1]: "babenum".
function part.keep_model_and_load_next(self, s)
    local _
    s:reserve(1)
    _, s[-1] = self:get_shared_value("babenum", 0)
    local babe_number = s[-1]
    if babe_number ~= 0 then
        if babe_number ~= 1 then
            if babe_number ~= 2 then
                if babe_number ~= 3 then
                    if babe_number ~= 4 then
                        if babe_number ~= 5 then
                            if babe_number ~= 6 then
                                if babe_number == 7 then
                                    self:spawn_actor("BABEH", "dumbabe")
                                end
                            else
                                self:spawn_actor("BABEG", "dumbabe")
                            end
                        else
                            self:spawn_actor("BABEF", "dumbabe")
                        end
                    else
                        self:spawn_actor("BABEE", "dumbabe")
                    end
                else
                    self:spawn_actor("BABED", "dumbabe")
                end
            else
                self:spawn_actor("BABEC", "dumbabe")
            end
        else
            self:spawn_actor("BABEB", "dumbabe")
        end
    else
        self:spawn_actor("BABE", "dumbabe")
    end
    if s[-1] < 7 then
        self:set_shared_value("babenum", 0, s[-1] + 1)
        s:push(0)
        s:call(at("loadbab"), 1)
    end
end

-- Second round: the old babes go, five new ones come, from number "babenum" on; behind 7 it goes on with 0.
-- s[-1]: "babekil", not used, s[-2]: "babenum".
function part.show_babes(self, s)
    local far_left, left, middle, right, far_right, _
    s:reserve(2)
    -- 1 tells the babes that are there ("dobabe") to go.
    local found
    found, s[-1] = self:get_shared_value("babekil", 0)
    if found ~= 0 then
        self:set_shared_value("babekil", 0, 1)
    else
        self:create_shared_value("babekil", 0, 1)
    end
    s:wait(1)
    self:set_shared_value("babekil", 0, 0)
    _, s[-2] = self:get_shared_value("babenum", 0)
    local first_babe = s[-2]
    if first_babe == 0 then
        far_left = self:spawn_actor("BABE", "dobabe")
        left = self:spawn_actor("BABEB", "dobabe")
        middle = self:spawn_actor("BABEC", "dobabe")
        right = self:spawn_actor("BABED", "dobabe")
        far_right = self:spawn_actor("BABEE", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 1 then
        far_left = self:spawn_actor("BABEB", "dobabe")
        left = self:spawn_actor("BABEC", "dobabe")
        middle = self:spawn_actor("BABED", "dobabe")
        right = self:spawn_actor("BABEE", "dobabe")
        far_right = self:spawn_actor("BABEF", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 2 then
        far_left = self:spawn_actor("BABEC", "dobabe")
        left = self:spawn_actor("BABED", "dobabe")
        middle = self:spawn_actor("BABEE", "dobabe")
        right = self:spawn_actor("BABEF", "dobabe")
        far_right = self:spawn_actor("BABEG", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 3 then
        far_left = self:spawn_actor("BABED", "dobabe")
        left = self:spawn_actor("BABEE", "dobabe")
        middle = self:spawn_actor("BABEF", "dobabe")
        right = self:spawn_actor("BABEG", "dobabe")
        far_right = self:spawn_actor("BABEH", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 4 then
        far_left = self:spawn_actor("BABEE", "dobabe")
        left = self:spawn_actor("BABEF", "dobabe")
        middle = self:spawn_actor("BABEG", "dobabe")
        right = self:spawn_actor("BABEH", "dobabe")
        far_right = self:spawn_actor("BABE", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 5 then
        far_left = self:spawn_actor("BABEF", "dobabe")
        left = self:spawn_actor("BABEG", "dobabe")
        middle = self:spawn_actor("BABEH", "dobabe")
        right = self:spawn_actor("BABE", "dobabe")
        far_right = self:spawn_actor("BABEB", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 6 then
        far_left = self:spawn_actor("BABEG", "dobabe")
        left = self:spawn_actor("BABEH", "dobabe")
        middle = self:spawn_actor("BABE", "dobabe")
        right = self:spawn_actor("BABEB", "dobabe")
        far_right = self:spawn_actor("BABEC", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    elseif first_babe == 7 then
        far_left = self:spawn_actor("BABEH", "dobabe")
        left = self:spawn_actor("BABE", "dobabe")
        middle = self:spawn_actor("BABEB", "dobabe")
        right = self:spawn_actor("BABEC", "dobabe")
        far_right = self:spawn_actor("BABED", "dobabe")
        s:push(far_left, left, middle, right, far_right)
        s:call(part.place_babes, 5)
    end
end

-- Places five babes in a half circle; the arguments s[-5] to s[-1] are the actors from the left to the right.
-- The two at the ends are hidden: they only wait for their turn.
function part.place_babes(self, s)
    s:reserve(5)
    self.object_a = s[-5]
    self.object_a.pos_x = -1400
    self.object_a.pos_z = 2200
    self.object_a.hidden = 1
    self.object_a = s[-4]
    self.object_a.pos_x = -700
    self.object_a.pos_z = 1600
    self.object_a = s[-3]
    self.object_a.pos_x = 0
    self.object_a.pos_z = 1000
    self.object_a = s[-2]
    self.object_a.pos_x = 700
    self.object_a.pos_z = 1600
    self.object_a = s[-1]
    self.object_a.pos_x = 1400
    self.object_a.pos_z = 2200
    self.object_a.hidden = 1
    return s:ret(1)
end

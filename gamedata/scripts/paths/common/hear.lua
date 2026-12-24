-- Script hear (OBJ) of the item COMMON in PATHS.
-- An enemy hears another one of his group call (see DoChase) and attacks, too. Takes all messages.
-- s[-1]: kind of the message; 1431259219 = the letters "SHOU".
script("hear", "OBJ", function(self, s)
    local got_message
    s:reserve(1)
    game.debug_print("hear", self.model.use_count)
    while true do
        got_message, s[-1] = s:receive_message()
        if got_message == 0 then
            break
        end
        if s[-1] == 1431259219 then
            game.debug_print("got")
            self:spawn_sibling(at("DoChase"))
        end
    end
end)

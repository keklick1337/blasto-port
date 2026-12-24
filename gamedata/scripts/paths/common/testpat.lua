-- Script TESTPAT (OBJ) of the item COMMON in PATHS.
-- The script of Blasto himself, started by the game when he appears. In spite of its name it is no test: it lets his
-- head move while he speaks.
script("TESTPAT", "OBJ", function(self, s)
    self:on_event("talking", event.speech_state, 1)
    s:wait(1)
    s:set_script_name("blasto")
end)

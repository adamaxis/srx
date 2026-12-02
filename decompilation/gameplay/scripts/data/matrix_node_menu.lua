-- ROM node-menu text for 0x54662, extracted from the US Genesis ROM.
-- 0x1664D8 holds six 10-byte records indexed by the node function byte
-- (FF1100+0): {long title stream, word last option index, long handler
-- table}. 0x54802 prints the stream with 0xC0DA at name-table $C418
-- (x=96, y=64); each 0x80 byte starts the next 8-pixel row at the same x,
-- and 0xFF ends it. The option labels are part of the same stream, so the
-- rows below keep the ROM padding and blank rows exactly; the host draws
-- row N at y = 64 + 8*N. The 0xC376 cursor starts at $C698 (row 5, x=96)
-- and 0xC3C6 doubles FFF0DC, so options are 16 pixels apart. 0x54816 then
-- prints the divider stream 0x166696 at $C596 (x=88, y=88).
return {
  divider = " [\\\\\\\\\\\\\\\\\\\\\\\\\\\\\\",  -- 0x166696
  streams = {
    [0] = {  -- 0x166514, last option 0
      " System Access",
      "     Node",
      "",
      "",
      "",
      "  Enter System",
    },
    [1] = {  -- 0x166544, last option 2
      "    Central",
      "Processing Unit",
      "",
      "",
      "",
      "  Go To Node",
      "",
      "  Cancel Alert",
      "",
      "  Crash System",
    },
    [2] = {  -- 0x16659C, last option 0
      " Sub-Processor",
      "     Unit",
      "",
      "",
      "",
      "  Leave Node",
    },
    [3] = {  -- 0x1665CA, last option 1
      " Input/Output",
      "     Port",
      "",
      "",
      "",
      "  Leave Node",
      "",
      "  Lockout",
    },
    [4] = {  -- 0x166642, last option 2
      "   Datastore",
      "",
      "",
      "",
      "",
      "   Leave Node",
      "",
      "   Transfer Data",
      "",
      "   Erase",
    },
    [5] = {  -- 0x166606, last option 1
      "  Slave Module",
      "",
      "",
      "",
      "",
      "   Leave Node",
      "",
      "   Turn Off Node",
    },
  },
  -- Node-window messages: 0x549E4 clears the window ($C312, 22x16 tiles)
  -- and each stream is printed by 0xC0DA at its own name-table address.
  -- Keyed by enums.MatrixMessageId suffix; text = nil uses the catalog copy.
  messages = {
    ACTION_FAILED = { { vram = 0xC598 } },          -- 0x54908/0x54918
    ALERT_CANCELLED = { { vram = 0xC518 } },        -- 0x54AF0/0x54B0C
    NO_ALERTS = { { vram = 0xC518 } },              -- 0x54AF0/0x54B22
    SYSTEM_ALERT = { { vram = 0xC496 } },           -- 0x54ACE
    OFFLINE = { { vram = 0xC61A } },                -- 0x54C52
    UPLOAD_DONE = { { vram = 0xC416 } },            -- 0x54CCE
    OBJECTIVE_FOUND = { { vram = 0xC416 } },        -- 0x54D0C
    SEARCHING = { { vram = 0xC416 } },              -- 0x54D26
    NOTHING = { { vram = 0xC514 } },                -- 0x5504C
    DOWNLOAD_CANCELLED = { { vram = 0xC896 } },     -- 0x54EC4
    FIVE_FILES = { { vram = 0xC61A } },             -- 0x54EFA
    NO_STORAGE = { { vram = 0xC79C, text = "No available" },  -- 0x54F2E
                   { vram = 0xC820, text = "storage!" } },    -- 0x54F40
    STORED_OBJECTIVE = { { vram = 0xC59A } },       -- 0x55010
    STORED = { { vram = 0xC89A } },                 -- 0x55030
    STORY_FILE = { { vram = 0xC616 } },             -- 0x5558E
    ERASE_OBJECTIVE = { { vram = 0xC594 } },        -- 0x555F8/0x55608
    ERASED = { { vram = 0xC594 } },                 -- 0x55602/0x55608
    LOCKOUT = { { vram = 0xC516 } },                -- 0x55634
    SYSTEM_OVERLOAD = { { vram = 0xC498 } },        -- 0x198E2
  },
  -- 0x54D3A prints one 0x166848 "." per 21 VBlanks from $C524, 2 bytes on.
  search_dot_vram = 0xC524,
}

# Porting a `native/game_*.hpp` file to Minecraft 1.26.70

Nickel's game code was written for the **reference build** (Minecraft 1.26.62.1). 1.26.63 and 1.26.65 are the same code
moved around (handled by `Rva()`). **1.26.70 is recompiled**: functions moved and changed, object layouts shifted,
vtables were reorganised. Nickel must keep working on 1.26.62 / 63 / 65 **and** work on 1.26.70.

Read `reports/port-1.26.70/NOTES.md` for the findings so far.

## What is in place

- `native/game_build.hpp`: profile "Minecraft 1.26.70.3" with `layout=1`.
  - `Rva(reference address)` gives the address in the running build. In 1.26.70 it comes from `tools/port70/map.json`
    plus the fragments `tools/port70/map.d/*.json`; an address that is not there gives 0 and `CodeIs` / `HookTargetIs`
    refuse it (the hook is not installed).
  - `V70(reference value, 1.26.70 value)`: any constant that differs in 1.26.70 (field offset, vtable offset, size,
    stride...).
  - `F_<CLASS>(reference field offset)` and `VT_<CLASS>(reference vtable offset)`: generated from
    `tools/port70/layout.json` + `tools/port70/layout.d/*.json` by `tools/port70/layout.py`
    (`native/generated_layout_1_26_70.hpp`). An offset the tables do not cover **does not compile**. Existing classes:
    `Actor` (the Actor / Mob / Player / LocalPlayer object, voted on the LocalPlayer vtable), `Client` (ClientInstance).
  - `CodeIs` / `HookTargetIs`: the byte arrays written in the source are the reference build's. Leave them. In 1.26.70
    they are compared with the new build's own bytes at the mapped address (table `kCode`, generated).
- Gate, two barriers:
  - `native/port70_gate.hpp` / `port70_gate_end.hpp`: a file not ported yet includes them; inside,
    `Supported` / `Client` / `Local` fail in 1.26.70, so its functions give up as in an unsupported build.
  - `menu.cpp` `Ported70()`: a module not listed is a "Soon" card in 1.26.70. **Do not edit menu.cpp**; report instead.
- `game_read.hpp` is ported (client instance, local player, position, yaw): use it as the example.

## Your job on each file you are given

Make every function of the file correct in 1.26.70 **without changing what it does in the reference build**, then
remove the two `port70_gate` includes of the file. Never change a reference value: wrap it.

Go through **every numeric literal in code** (not in comments) and every game call. For each one decide:

1. **Not a game layout** — leave as is: Nickel's own structs, buffers Nickel builds itself, MSVC standard library
   layouts (std::string 0x20 bytes: data/+0x10 size/+0x18 capacity; std::vector begin/end/cap; std::map node left +0,
   parent +8, right +0x10, nil +0x19, key +0x20; shared_ptr control block), EnTT registry / sparse set internals already
   used by `Storage` / `Packed` / `Element` in game_read.hpp (checked in 1.26.70), masks, hashes, FNV constants,
   component name hashes, enum values, packet ids (check an id only if something looks off).
2. **Game address** in `Rva(0x...)` (function, hook target, global, vtable): find the 1.26.70 address
   (`f.py fn`, `f.py data`, `f.py vt`) and add it to **your** fragment `tools/port70/map.d/<your group>.json`
   (`{"code": {"0xREF": "0xNEW"}, "data": {"0xREF": "0xNEW"}}`).
   - Accept a function match only when it is clearly the same function: sequence score >= 0.9 with a margin, or you
     read the diff (`f.py diff`) and it is the same logic. A weak match is not evidence.
   - **Leaf functions** (no exception-table entry: `f.py fn` says so) and tiny functions: find them through who calls
     or references them (`f.py xref ref 0x...`, then the matching caller / vtable slot in 1.26.70), and compare the
     instructions (`f.py dis`).
   - **A hook** also needs: same arguments in the same registers, same meaning (read the diff when the score is below
     ~0.97 or the size changed), and every field its detour reads ported.
   - **An address inside a function** (`Rva(0xF)+0x5c`, a patched instruction, a call site, a jump): it must be written
     as its own full reference address (`Rva(0xF005c)`), and mapped to the matching 1.26.70 instruction
     (`f.py site`). Never keep "function + offset": the inner offset changed. If the code patches or decodes bytes there
     (NOPs, changed immediates, reads registers / stack slots of that spot), compare both instructions byte by byte
     (`f.py dis ref|new`) and make every such detail `V70(...)`; if the new code is shaped differently, do not force it:
     leave that function unported (see "When you cannot prove it").
   - Never write a 1.26.70 address (>= 0x100000) as a literal in a source file: addresses live in the map only
     (tools/check_game_builds.py treats every such literal as a reference address).
3. **Field offset of a game object** (`actor+0x...`, `*(x+0x48)`...): find the 1.26.70 offset with evidence, by one of:
   - the object has a vtable: get its field table (`cls.py 0xNEW_VTABLE [0xREF_VTABLE]`, or `f.py vt ref|new` to find the
     other build's vtable), add the class to **your** layout fragment, use `F_<CLASS>(offset)`;
   - a game function reads that field (the comments of the file usually name the function or the hook that hands the
     pointer; else find one with `f.py xref` / by reading the callers): `f.py disp 0xREF_FUNC 0xOFFSET` shows the same
     instruction in 1.26.70. Then write `V70(old,new)` — or nothing when it did not move, but keep the proof in your report;
   - the live game (read-only, see below) when the value is recognisable (a position, a name, a count).
   Two independent agreeing signs are better than one. Fields before the first inserted member of a class do not move,
   but you only know where that is from the table.
4. **Vtable call** (`Virtual(context,object,0x...)`, `*(table+0x...)`): the slot may have moved. Compare the two vtables
   (`vtab.py 0xREF_VT 0xNEW_VT first last` matches each slot's function; `cls.py` prints the aligned count) and write
   `VT_<CLASS>(0x...)` with the checked pairs in your layout fragment ("slots"), or `V70(old,new)`. Check also that the
   function still takes the same arguments.
5. **Sizes and strides of game structs** (component element sizes passed to `Element(...,stride,...)`, record sizes,
   allocation sizes, loop steps over game arrays): they change when the struct changed. Prove them like fields
   (`f.py disp` on a function that walks or allocates them — look for `imul`, `add reg, size`, `lea [reg+reg*8]`, the
   allocation size before a constructor call).
6. **Packets the game builds or parses** (fields of packet objects, of hit results, of input structs...): same rule,
   prove each offset on the function that writes or reads it. Packets Nickel builds itself by calling a game
   constructor must match that constructor's 1.26.70 size and fields.

### When you cannot prove it

Do **not** guess. A wrong offset or slot in 1.26.70 calls the wrong game function or writes over game memory.
Keep that function off in 1.26.70 and say so:

```cpp
inline bool Thing(...){
 if(Unported70())return false;   // port70: <what is missing>
```

(`Unported70()` is in game_read.hpp; return the function's normal failure value.) A function that only calls other
functions needs nothing. The file's gate includes may be removed only when every function is either ported or starts
with such a line. If most of a file cannot be proved, leave its gate includes in place and report why.

## Tools

Run everything from the repository root with a Python that has capstone and numpy (below: `PY`; `check.cmd` reads the
environment variable `PY`, default `python`).
All addresses are RVAs in hex. The header of `tools/port70/f.py` lists every command:

```
PY tools/port70/f.py fn 0xREF [...]          function of the reference build -> 1.26.70, with scores
PY tools/port70/f.py site 0xREF_INSN [...]   one instruction -> the matching 1.26.70 instruction
PY tools/port70/f.py disp 0xREF_FUNC 0xDISP  how the uses of an offset / immediate in a function moved
PY tools/port70/f.py dis ref|new 0xADDR [n]  disassemble
PY tools/port70/f.py diff 0xREF_FUNC         instruction diff with its match
PY tools/port70/f.py data 0xREF_DATA [...]   a global's 1.26.70 address
PY tools/port70/f.py vt ref|new 0xVTABLE     the same vtable in the other build
PY tools/port70/f.py xref ref|new 0xADDR     who references a function (calls, vtable slots)
PY tools/port70/cls.py 0xNEW_VT [0xREF_VT]   field table of a class voted by its virtual functions (old -> new, votes)
PY tools/port70/vtab.py 0xREF_VT 0xNEW_VT [first last]   slot by slot (function matched), shows where each slot went
PY tools/port70/deport.py [n]                 before committing: HEAD against the working tree with V70 / F_ / VT_ undone;
                                              what is left is every real change to the reference builds' code path (n = shown per file)
```

`fn` on a big function takes a while the first time (results are cached). The reference executable is
`sources/minecraft/Minecraft.Windows.exe.ANALYSIS_ONLY`, the 1.26.70 one `build/ingame/mc-1.26.70/Minecraft.Windows.exe`.
The reference build has no RTTI for game classes: a vtable is found from an object (live), from a constructor
(`lea reg,[rip+vtable]; mov [obj],reg`) or from the comments.

Layout fragment `tools/port70/layout.d/<your group>.json`:

```json
{"classes": {"Level": {"vt": "0x1045b040", "ref": "0x...", "points": [["0x250", "0x258"]], "slots": [["0x910", "0x840"]]}}}
```

`vt` / `ref` are the 1.26.70 / reference vtables (the votes come from them; a class without vtable has only `points`).
`points` are field pairs you proved yourself; `slots` vtable offset pairs you proved. Class names are shared by all
fragments: use the game's own names (Actor, Client, Level, Dimension, BlockSource, GameMode, ItemStack, Item, Block,
BlockLegacy, Container, PlayerInventory, GuiData, LevelRenderer, Options, MinecraftGame, Minecraft, PacketSender,
NetworkHandler, `<Name>Packet`...). If another fragment already defines a class, reuse its name and add only your points.
A range of the generated table covers the offsets between two voted fields that moved by the same amount; an offset in a
gap between two different deltas is not covered: prove it and add a point.

### Live game (read-only)

A Minecraft 1.26.70 with Nickel loaded sits in a singleplayer creative world; its PID is in `build/port70-pid.txt`.
You may **read its memory only**, with `tools/port70/live.py` / `chain.py` (ReadProcessMemory):

```python
import sys; sys.path.insert(0, 'tools/port70')
from chain import Game
g = Game(int(open('build/port70-pid.txt').read()))
client, registry, entity, actor = g.local()          # None outside a world
g.rva(g.q(actor))                                    # vtable RVA of an object
g.dump(actor + 0x240, 0x40)                          # qwords, with vtable RVAs of what they point at
e = g.element(registry, entity, 'AttributesComponent', 0x50)   # a component element of the local player
```

Do not touch its window, do not write to it, do not start or stop games, do not use computer-use or browser tools.
It is not connected to a server: what needs a server (other players, transport, latency) cannot be seen live.

## Rules

- Edit only the files you were given, your two fragments and your report. Not menu.cpp, not game_read.hpp, not
  game_build.hpp, not the tools, not generated files (they are regenerated by the check).
- Keep each file's encoding (some start with a UTF-8 BOM), line endings and the code style of the file (dense lines,
  comments in English explaining the why). Update a comment that states an offset only by adding the 1.26.70 value.
- No git commands that change anything, no cmake build, no tests run: only the syntax check:
  `cmd /c "tools\port70\check.cmd build\port70-check-<your group>.txt"` (15 s; regenerates the tables from all
  fragments, then compiles menu.cpp and overlay.cpp syntax-only). Other agents edit other files at the same time: only
  errors in **your** files are yours; rerun if someone else's fragment was half-written.
- Report in `reports/port-1.26.70/<your group>.md` (short, factual):
  1. per file: gate removed or not;
  2. a table of everything that **changed** (old -> new, how it was proved: tool output in a few words);
  3. what you checked and found **unchanged**, in one line each group (function + offsets);
  4. every function left unported (`Unported70`) and exactly what is missing;
  5. anything that needs a server or an in-game action to confirm.
  Your final message: the same in ~15 lines. Say plainly what is not done.

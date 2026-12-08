// Gate of the 1.26.70 port (reports/port-1.26.70/NOTES.md). 1.26.70 is a recompiled build: object layouts, vtable slots
// and functions changed, so code written for the reference build must not run there until it is ported.
// A game_*.hpp file that is NOT ported yet includes this file after its own #include lines and port70_gate_end.hpp on
// its last line: inside, Supported / Client / Local are the *Ref variants (game_read.hpp), which fail in a build with
// another layout, so every function of the file gives up there as it does in an unsupported build.
// Porting a file = F_<CLASS>() / VT_<CLASS>() / V70() on what changed, its addresses in tools/port70/map.json, then
// removing these two includes. No include guard: the pair is used by every file.
#define Supported SupportedRef
#define Client ClientRef
#define Local LocalRef

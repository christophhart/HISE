#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj8 { span<span<float, 3>, 2> frames; int tail = 7; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj8>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj8) == 48, "SNEX ABI mismatch: Obj8 size");
static_assert(alignof(Obj8) == 16, "SNEX ABI mismatch: Obj8 alignment");
static_assert(offsetof(Obj8, frames) == 0, "SNEX ABI mismatch: Obj8::frames offset");
static_assert(sizeof(decltype(Obj8::frames)) == 32, "SNEX ABI mismatch: Obj8::frames size");
static_assert(offsetof(Obj8, tail) == 32, "SNEX ABI mismatch: Obj8::tail offset");
static_assert(sizeof(decltype(Obj8::tail)) == 4, "SNEX ABI mismatch: Obj8::tail size");

#endif

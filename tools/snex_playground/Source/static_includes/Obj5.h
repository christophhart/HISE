#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj5 { double a = 1.0; int b = 2; float c = 3.0f; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj5>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj5) == 16, "SNEX ABI mismatch: Obj5 size");
static_assert(alignof(Obj5) == 8, "SNEX ABI mismatch: Obj5 alignment");
static_assert(offsetof(Obj5, a) == 0, "SNEX ABI mismatch: Obj5::a offset");
static_assert(sizeof(decltype(Obj5::a)) == 8, "SNEX ABI mismatch: Obj5::a size");
static_assert(offsetof(Obj5, b) == 8, "SNEX ABI mismatch: Obj5::b offset");
static_assert(sizeof(decltype(Obj5::b)) == 4, "SNEX ABI mismatch: Obj5::b size");
static_assert(offsetof(Obj5, c) == 12, "SNEX ABI mismatch: Obj5::c offset");
static_assert(sizeof(decltype(Obj5::c)) == 4, "SNEX ABI mismatch: Obj5::c size");

#endif

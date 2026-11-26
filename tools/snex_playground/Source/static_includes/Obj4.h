#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj4 { int a = 1; float b = 2.0f; double c = 3.0; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj4>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj4) == 16, "SNEX ABI mismatch: Obj4 size");
static_assert(alignof(Obj4) == 8, "SNEX ABI mismatch: Obj4 alignment");
static_assert(offsetof(Obj4, a) == 0, "SNEX ABI mismatch: Obj4::a offset");
static_assert(sizeof(decltype(Obj4::a)) == 4, "SNEX ABI mismatch: Obj4::a size");
static_assert(offsetof(Obj4, b) == 4, "SNEX ABI mismatch: Obj4::b offset");
static_assert(sizeof(decltype(Obj4::b)) == 4, "SNEX ABI mismatch: Obj4::b size");
static_assert(offsetof(Obj4, c) == 8, "SNEX ABI mismatch: Obj4::c offset");
static_assert(sizeof(decltype(Obj4::c)) == 8, "SNEX ABI mismatch: Obj4::c size");

#endif

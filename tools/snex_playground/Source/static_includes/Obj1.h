#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj1 { int x = 90; span<double, 3> data; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj1>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj1) == 48, "SNEX ABI mismatch: Obj1 size");
static_assert(alignof(Obj1) == 16, "SNEX ABI mismatch: Obj1 alignment");
static_assert(offsetof(Obj1, x) == 0, "SNEX ABI mismatch: Obj1::x offset");
static_assert(sizeof(decltype(Obj1::x)) == 4, "SNEX ABI mismatch: Obj1::x size");
static_assert(offsetof(Obj1, data) == 16, "SNEX ABI mismatch: Obj1::data offset");
static_assert(sizeof(decltype(Obj1::data)) == 32, "SNEX ABI mismatch: Obj1::data size");

#endif

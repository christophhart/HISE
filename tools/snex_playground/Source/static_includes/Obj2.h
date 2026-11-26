#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj2 { double x = 90; span<double, 3> data; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj2>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj2) == 48, "SNEX ABI mismatch: Obj2 size");
static_assert(alignof(Obj2) == 16, "SNEX ABI mismatch: Obj2 alignment");
static_assert(offsetof(Obj2, x) == 0, "SNEX ABI mismatch: Obj2::x offset");
static_assert(sizeof(decltype(Obj2::x)) == 8, "SNEX ABI mismatch: Obj2::x size");
static_assert(offsetof(Obj2, data) == 16, "SNEX ABI mismatch: Obj2::data offset");
static_assert(sizeof(decltype(Obj2::data)) == 32, "SNEX ABI mismatch: Obj2::data size");

#endif

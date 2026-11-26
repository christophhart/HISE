#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj9 { int enabled = true; int count = 2; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj9>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj9) == 8, "SNEX ABI mismatch: Obj9 size");
static_assert(alignof(Obj9) == 4, "SNEX ABI mismatch: Obj9 alignment");
static_assert(offsetof(Obj9, enabled) == 0, "SNEX ABI mismatch: Obj9::enabled offset");
static_assert(sizeof(decltype(Obj9::enabled)) == 4, "SNEX ABI mismatch: Obj9::enabled size");
static_assert(offsetof(Obj9, count) == 4, "SNEX ABI mismatch: Obj9::count offset");
static_assert(sizeof(decltype(Obj9::count)) == 4, "SNEX ABI mismatch: Obj9::count size");

#endif

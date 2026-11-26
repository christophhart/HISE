#if SNEX_STATIC_CHECKS
// object definition: 
struct Inner7 { float a = 1.0f; double b = 2.0; }; struct Obj7 { int tag = 1; Inner7 inner; span<double, 2> data = {3.0}; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj7>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj7) == 48, "SNEX ABI mismatch: Obj7 size");
static_assert(alignof(Obj7) == 16, "SNEX ABI mismatch: Obj7 alignment");
static_assert(offsetof(Obj7, tag) == 0, "SNEX ABI mismatch: Obj7::tag offset");
static_assert(sizeof(decltype(Obj7::tag)) == 4, "SNEX ABI mismatch: Obj7::tag size");
static_assert(offsetof(Obj7, inner) == 8, "SNEX ABI mismatch: Obj7::inner offset");
static_assert(sizeof(decltype(Obj7::inner)) == 16, "SNEX ABI mismatch: Obj7::inner size");
static_assert(offsetof(Obj7, data) == 32, "SNEX ABI mismatch: Obj7::data offset");
static_assert(sizeof(decltype(Obj7::data)) == 16, "SNEX ABI mismatch: Obj7::data size");

#endif

#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj6 { span<float, 1> small = {1.0f}; int middle = 2; span<int, 5> big = {3}; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj6>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj6) == 64, "SNEX ABI mismatch: Obj6 size");
static_assert(alignof(Obj6) == 16, "SNEX ABI mismatch: Obj6 alignment");
static_assert(offsetof(Obj6, small) == 0, "SNEX ABI mismatch: Obj6::small offset");
static_assert(sizeof(decltype(Obj6::small)) == 16, "SNEX ABI mismatch: Obj6::small size");
static_assert(offsetof(Obj6, middle) == 16, "SNEX ABI mismatch: Obj6::middle offset");
static_assert(sizeof(decltype(Obj6::middle)) == 4, "SNEX ABI mismatch: Obj6::middle size");
static_assert(offsetof(Obj6, big) == 32, "SNEX ABI mismatch: Obj6::big offset");
static_assert(sizeof(decltype(Obj6::big)) == 32, "SNEX ABI mismatch: Obj6::big size");

#endif

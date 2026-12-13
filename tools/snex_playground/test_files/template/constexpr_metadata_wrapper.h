/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 3
  error: ""
  filename: "template/constexpr_metadata_wrapper"
END_TEST_DATA
*/

template <int NV> struct V
{
    static constexpr int NumTables = 2;

    static constexpr bool isPolyphonic()
    {
        return NV > 1;
    }
};

using InstanceType = V<12>;

InstanceType obj;

static constexpr bool isPolyphonic()
{
    return obj.isPolyphonic();
}

static constexpr int getNumTables()
{
    return InstanceType::NumTables;
}

int main(int input)
{
    return getNumTables() + isPolyphonic();
}

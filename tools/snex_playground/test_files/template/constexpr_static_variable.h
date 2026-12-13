/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 2
  error: ""
  filename: "template/constexpr_static_variable"
END_TEST_DATA
*/

template <int N> struct C
{
    static constexpr int NumTables = 2;

    int getNumTables()
    {
        return NumTables;
    }
};

int main(int input)
{
    C<12> obj;
    return obj.getNumTables();
}

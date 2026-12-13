/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/nested_scopes"
END_TEST_DATA
*/

/** Setup: Twelve nested lexical scopes with a distinct integer in each scope.
 *  Scenario: Accumulate every live local at the deepest scope.
 *  Expected: All twelve locals retain their values and sum to 78.
 */
int main(int input)
{
	int result = 0;
	{
		int a = 1;
		{
			int b = 2;
			{
				int c = 3;
				{
					int d = 4;
					{
						int e = 5;
						{
							int f = 6;
							{
								int g = 7;
								{
									int h = 8;
									{
										int i = 9;
										{
											int j = 10;
											{
												int k = 11;
												{
													int l = 12;
													result = a + b + c + d + e + f + g + h + i + j + k + l;
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	return result != 78;
}

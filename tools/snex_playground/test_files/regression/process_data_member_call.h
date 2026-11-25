/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<1>
  input: "zero.wav"
  output: "zero.wav"
  error: ""
  filename: "regression/process_data_member_call"
END_TEST_DATA
*/
int test(ProcessData<1>& data)
{
	auto fd = data.toFrameData();

	float sum = 0.2f;

	while(fd.next())
	{
		sum += fd[0];
	}

	return (int)sum;
}

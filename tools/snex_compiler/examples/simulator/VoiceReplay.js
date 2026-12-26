var TestSignal = {sampleRate:48000, data:[Signal.silence(2065), Signal.silence(2065)]};
var ParameterEvents = [
	{ID:"Level", Timestamp:0, Value:0.125},
	{ID:"Level", Timestamp:504, Value:0.25},
	{ID:"Level", Timestamp:512, Value:0.375},
	{ID:"Level", Timestamp:512, Value:0.5},
	{ID:"Level", Timestamp:536, Value:0.25},
	{ID:"Level", Timestamp:1024, Value:0.375},
	{ID:"Level", Timestamp:2056, Value:0.75}
];
var HiseEvents = [
	{Type:"NoteOn", Number:60, Value:127, Timestamp:0},
	{Type:"NoteOn", Number:67, Value:127, Timestamp:512},
	{Type:"NoteOff", Number:60, Value:0, Timestamp:1536},
	{Type:"NoteOff", Number:67, Value:0, Timestamp:2064}
];

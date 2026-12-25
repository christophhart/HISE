/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 60
  output: 1
  error: ""
  filename: "regression/event_message_holder"
END_TEST_DATA
*/

int main(int note)
{
	HiseEvent e;
	e.clear();
	if (!e.isEmpty() || e.isArtificial()) return 2;
	e.setType(HiseEvent::NoteOn);
	e.setNoteNumber(note);
	e.setVelocity(0);
	if (!e.isNoteOn() || e.isNoteOff()) return 3;
	e.setType(HiseEvent::NoteOff);
	e.setVelocity(47);
	if (!e.isNoteOff() || e.isNoteOn() || e.getVelocity() != 47) return 4;
	e.setTimestamp(641);
	e.delayEvent(7);
	if (e.getTimestamp() != 648 || e.getTimeStamp() != 648) return 5;
	e.setStartOffset(1025);
	e.setGain(-12);
	e.setTransposeAmount(-7);
	e.setCoarseDetune(3);
	e.setFineDetune(-25);
	if (e.getStartOffset() != 1025) return 10000 + e.getStartOffset();
	if (e.getGain() != -12) return 20000 + e.getGain();
	if (e.getTransposeAmount() != -7 || e.getCoarseDetune() != 3 || e.getFineDetune() != -25) return 7;
	e.setType(HiseEvent::Controller);
	e.setControllerNumber(74);
	e.setControllerValue(91);
	if (!e.isController() || e.getControllerNumber() != 74 || e.getControllerValue() != 91) return 8;
	e.setControllerNumber(HiseEvent::PitchWheelCCNumber);
	e.setControllerValue(12345);
	if (!e.isController() || e.getControllerNumber() != 128 || e.getControllerValue() != 12345) return 9;
	e.setControllerNumber(HiseEvent::AfterTouchCCNumber);
	e.setMonophonicAfterTouchPressure(53);
	if (!e.isMonophonicAfterTouch() || e.getMonophonicAftertouchPressure() != 53) return 10;
	e.setPolyAfterTouchNoteNumberAndPressureValue(note, 72);
	if (!e.isPolyAftertouch() || e.getPolyAfterTouchNoteNumber() != note) return 11;
	if (e.getPolyAfterTouchPressureValue() != 72 || e.getControllerNumber() != 129) return 12;
	if (e.isProgramChange() || e.getProgramChangeNumber() != -1) return 13;
	e.setType(HiseEvent::NoteOn);
	e.setNoteNumber(23);
	e.setType(HiseEvent::ProgramChange);
	e.ignoreEvent(1);
	if (!e.isProgramChange() || e.getProgramChangeNumber() != 23) return 14;
	return 1;
}

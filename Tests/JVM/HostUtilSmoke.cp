MODULE HostUtilSmoke;
  IMPORT CPmain, O3bbHostUtil, Util := O3hostUtil, Dates := O3baseDates,
    JL := java_lang, JU := java_util;
  VAR utc, local: Dates.Stamp; a,b,first,last: LONGINT; c: JU.Calendar;

  PROCEDURE Millis(IN stamp: Dates.Stamp; cal: JU.Calendar): LONGINT;
  BEGIN
    cal.clear();
    cal.set(stamp.year, stamp.month-1, stamp.day, stamp.hour, stamp.minute, stamp.second);
    cal.set(JU.Calendar.MILLISECOND,stamp.msec);
    RETURN cal.getTimeInMillis()
  END Millis;

BEGIN
  Util.ClockSet(O3bbHostUtil.ClockNew());
  Util.OutSet(O3bbHostUtil.LogNew()); Util.ErrSet(O3bbHostUtil.ErrNew());
  first := JL.System.currentTimeMillis();
  Util.clock.Utc(utc); Util.clock.Local(local);
  last := JL.System.currentTimeMillis();
  c := JU.Calendar.getInstance(JU.TimeZone.getTimeZone(MKSTR("UTC")));
  a := Millis(utc,c); ASSERT((a >= first) & (a <= last));
  c := JU.Calendar.getInstance();
  a := Millis(local,c); ASSERT((a >= first) & (a <= last));
  a := Util.clock.Ticks(); JL.Thread.sleep(20); b := Util.clock.Ticks();
  ASSERT((a >= 0) & (b >= a + 1));
  Util.err.Str("JVM stderr OK"); Util.err.Ln;
  Util.out.Str("O3 JVM host utilities OK"); Util.out.Ln
END HostUtilSmoke.

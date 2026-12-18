MODULE FoundationSmoke;
  IMPORT CPmain, Console, Const := O3baseConst, Crypt := O3baseCrypt;

  VAR input, decoded: ARRAY 3 OF BYTE;
      encoded: ARRAY 8 OF CHAR;
      copyright: ARRAY 128 OF CHAR;
      n: INTEGER;

BEGIN
  copyright := Const.copyright;
  ASSERT(copyright[0] = 0A9X);
  input[0] := 77; input[1] := 97; input[2] := 110;
  Crypt.Base64Code(input, 3, encoded);
  ASSERT(encoded$ = "TWFu");
  Crypt.Base64Decode(encoded, decoded, n);
  ASSERT(n = 3);
  ASSERT((decoded[0] = 77) & (decoded[1] = 97) & (decoded[2] = 110));
  Crypt.Base64Code(input, 1, encoded);
  ASSERT(encoded$ = "TQ==");
  Crypt.Base64Decode(encoded, decoded, n);
  ASSERT((n = 1) & (decoded[0] = 77));
  Console.WriteString("O3 JVM foundation OK");
  Console.WriteLn
END FoundationSmoke.

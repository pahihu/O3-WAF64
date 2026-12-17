MODULE AppReflectionSmoke;
IMPORT CPmain, Console, JL := java_lang, O3bbStartup, Objects := O3baseObjects,
  AppMovies, O3stdWebUser, O3baseObjects2, H := O3hostReflect;
VAR c: JL.Class; o: Objects.Object; movie: AppMovies.Movie;
    fields: Objects.Fields; r: H.Object; name: ARRAY 256 OF CHAR;
BEGIN
  O3bbStartup.InitHosts;
  (* Initialise the original modules after host factories are installed. *)
  c := JL.Class.forName(MKSTR("CP.O3stdWebUser.O3stdWebUser"));
  c := JL.Class.forName(MKSTR("CP.AppMovies.AppMovies"));
  o := Objects.New("AppMovies.Movie"); ASSERT(o IS AppMovies.Movie);
  movie := o(AppMovies.Movie); ASSERT(movie.pk # NIL); ASSERT(movie.title # NIL);
  ASSERT(movie.year # NIL); ASSERT(movie.description # NIL);
  movie.Qualident(name); ASSERT(name = "AppMovies.Movie");
  fields := movie.Fields(); ASSERT(fields # NIL); ASSERT(LEN(fields) = 12);
  r := H.factory.ObjectGet(movie); ASSERT(r.Field("title").Ptr() # NIL);
  o := Objects.New("O3stdWebUser.User"); ASSERT(o IS O3stdWebUser.User);
  Console.WriteString("O3 JVM original application reflection OK"); Console.WriteLn
END AppReflectionSmoke.

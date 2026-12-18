(* GPLv3
	Copyright (C) 1998 - 2009, Werner Braun,
			O³ Software GmbH & Co. KG, Germany
			http://www.o3-software.de

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*)

MODULE O3bbHostReflect;		(* äöüßÄÖÜ *)
(** BlackBox-Implementation of O3hostReflect *)
(* History
2009-04-30	wb	layout changes
2007-05-25	wb	adaption to modified Types
2007-05-10	wb	interface modifications
20.08.2005	wb	Debugging von Object.Name
09.08.2005	wb	Adaption to changed definition
01.05.2005	wb	Object.name auch bei Array-Elem mit sinnigem Wert besetzten
28.04.2005	wb	Factory.New modifiziert
21.04.2005	wb	implemented Factory.GetCompileDate
13.04.2005	wb	changed Mod-Name, Added Factory.New
01.04.2005	wb	first version, untested
*)
IMPORT
	Dates := O3baseDates,
	Meta,
	O3hostReflect,
	Strings := O3baseStrings,
	Types := O3baseTypes;

CONST
	copyright* = Types.copyright;
	license* = Types.license;

TYPE
	Factory = POINTER TO RECORD (O3hostReflect.Factory) END;

	Object = POINTER TO RECORD (O3hostReflect.Object)
		item : Meta.Item;
		name : Types.StrPtr;
	END;

PROCEDURE (f : Factory) ObjectGet (obj : ANYPTR) : O3hostReflect.Object;
	VAR o : Object;
	BEGIN
		ASSERT(obj # NIL,20);
		NEW(o); Meta.GetItem(obj,o.item);
		IF o.item.Valid() THEN
			RETURN o
		ELSE
			RETURN NIL
		END;
	END ObjectGet;

PROCEDURE (f : Factory) New (IN typeName : ARRAY OF CHAR) : ANYPTR;
BEGIN RETURN Meta.NewNamed(typeName) END New;

PROCEDURE New* () : O3hostReflect.Factory;
	VAR f : Factory;
	BEGIN
		NEW(f); RETURN f
	END New;




PROCEDURE (o : Object) Valid () : BOOLEAN;
	BEGIN
		RETURN o.item.Valid()
	END Valid;

PROCEDURE (o : Object) Type () : INTEGER;
	BEGIN
		ASSERT(o.Valid(),20);
		CASE o.item.typ OF
			Meta.boolTyp : RETURN O3hostReflect.typBoolean
		|	Meta.sCharTyp : RETURN O3hostReflect.typShortchar
		|	Meta.charTyp : RETURN O3hostReflect.typChar
		|	Meta.byteTyp : RETURN O3hostReflect.typByte
		|	Meta.sIntTyp : RETURN O3hostReflect.typShortint
		|	Meta.intTyp : RETURN O3hostReflect.typInteger
		|	Meta.longTyp : RETURN O3hostReflect.typLongint
		|	Meta.sRealTyp : RETURN O3hostReflect.typShortreal
		|	Meta.realTyp : RETURN O3hostReflect.typReal
		|	Meta.setTyp : RETURN O3hostReflect.typSet
		|	Meta.arrTyp : RETURN O3hostReflect.typArray
		|	Meta.anyRecTyp, Meta.recTyp : RETURN O3hostReflect.typRecord
		|	Meta.anyPtrTyp, Meta.ptrTyp : RETURN O3hostReflect.typPointer
		ELSE
			RETURN 0
		END;
	END Type;

PROCEDURE (o : Object) ReadOnly () : BOOLEAN;
	BEGIN
		ASSERT(o.Valid(),20);
		RETURN o.item.vis <= Meta.readOnly
	END ReadOnly;

PROCEDURE (o : Object) Name (OUT name : ARRAY OF CHAR);
	BEGIN
		ASSERT(o.Valid(),20);
		IF o.name # NIL THEN name := o.name$
		ELSE name := ""
		END;
	END Name;

PROCEDURE (o : Object) TypeName (OUT typename : ARRAY OF CHAR);
BEGIN o.item.TypeName(typename) END TypeName;

PROCEDURE (o : Object) ArrayElem (index : INTEGER) : O3hostReflect.Object;
	VAR
		elem : Object;
		num : ARRAY 32 OF CHAR;
	BEGIN
		ASSERT((index >= 0) & (index < o.item.Len()),20);
		NEW(elem);
		o.item.Index(index,elem.item);
		IF elem.item.Valid() THEN
			Strings.IntToStr(index,num);
			IF o.name # NIL THEN elem.name := Types.SpNew(o.name$ + "[" + num$ + "]")
            ELSE elem.name := Types.SpNew(num$) END;
			RETURN elem
		ELSE
			RETURN NIL
		END;
	END ArrayElem;

PROCEDURE (o : Object) ArrayLen () : INTEGER;
	BEGIN
		RETURN o.item.Len()
	END ArrayLen;

PROCEDURE (o : Object) Field (IN name : ARRAY OF CHAR) : O3hostReflect.Object;
	VAR
		field : Object;
	BEGIN
		ASSERT(name # "",20);
		NEW(field);
		o.item.Lookup(name,field.item);
		IF field.item.Valid() THEN
			field.name := Types.SpNew(name$);
			RETURN field
		ELSE
			RETURN NIL
		END;
	END Field;

PROCEDURE (o : Object) Fields () : O3hostReflect.ObjArr;
VAR names: Meta.Names; objects: O3hostReflect.ObjArr; i: INTEGER; name: Meta.Name;
BEGIN
  names := o.item.FieldNames();
  IF names = NIL THEN RETURN NIL END;
  NEW(objects,LEN(names));
  FOR i := 0 TO LEN(names)-1 DO
    Meta.Copy(names[i],name); objects[i] := o.Field(name);
    ASSERT(objects[i] # NIL)
  END;
  RETURN objects
END Fields;

PROCEDURE (o : Object) Bool () : BOOLEAN;
	BEGIN
		RETURN o.item.BoolVal()
	END Bool;

PROCEDURE (o : Object) BoolSet (b : BOOLEAN);
	BEGIN
		o.item.PutBoolVal(b);
	END BoolSet;

PROCEDURE (o : Object) Char () : CHAR;
	BEGIN
		RETURN o.item.CharVal()
	END Char;

PROCEDURE (o : Object) CharSet (c : CHAR);
	BEGIN
		o.item.PutCharVal(c);
		(* falls das bei Shortchar nicht funktioniert item.PutIntVal statt dessen verwenden *)
	END CharSet;

PROCEDURE (o : Object) Int () : INTEGER;
	BEGIN
		RETURN o.item.IntVal()
	END Int;

PROCEDURE (o : Object) IntSet (i : INTEGER);
	BEGIN
		o.item.PutIntVal(i);
	END IntSet;

PROCEDURE (o : Object) Long () : LONGINT;
	BEGIN
		RETURN o.item.LongVal()
	END Long;

PROCEDURE (o : Object) LongSet (i : LONGINT);
	BEGIN
		o.item.PutLongVal(i);
	END LongSet;

PROCEDURE (o : Object) Ptr () : ANYPTR;
	BEGIN
		RETURN o.item.PtrVal()
	END Ptr;

PROCEDURE (o : Object) PtrSet (ptr : ANYPTR);
	BEGIN
		o.item.PutPtrVal(ptr);
	END PtrSet;

PROCEDURE (o : Object) Real () : REAL;
	BEGIN
		RETURN o.item.RealVal()
	END Real;

PROCEDURE (o : Object) RealSet (r :REAL);
	BEGIN
		o.item.PutRealVal(r);
	END RealSet;

PROCEDURE (o : Object) Set () : SET;
	BEGIN
		RETURN o.item.SetVal()
	END Set;

PROCEDURE (o : Object) SetSet (s : SET);
	BEGIN
		o.item.PutSetVal(s);
	END SetSet;

PROCEDURE (o : Object) Str(OUT s : ARRAY OF CHAR):BOOLEAN;
	VAR
		ok : BOOLEAN;
	BEGIN
		o.item.GetStringVal(s,ok);
		RETURN ok
	END Str;

PROCEDURE (o : Object) StrSet (IN s : ARRAY OF CHAR):BOOLEAN;
	VAR
		ok : BOOLEAN;
	BEGIN
		o.item.PutStringVal(s,ok);
		RETURN ok
	END StrSet;

END O3bbHostReflect.

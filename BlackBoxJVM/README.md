# Reusable headless BlackBox compatibility layer

Place independently reusable CP compatibility modules in Mod. Implement only
the original non-GUI contracts actually needed by O3, preserving names and
semantics rather than fabricating empty stubs. The JVM owns memory management;
do not copy native pointer layouts or SYSTEM address tricks. Use Java APIs
for platform services where necessary. Meta.cp implements the record/array/scalar reflection subset of BlackBox
Meta used by O3hostReflect. Build-time jvm_meta.py generates the
bbmeta.properties resource from GPCP's exported symbols and generated
classes; include this resource in the classpath whenever using Meta.
Only exported fields are enumerated, including inherited fields;
read-only fields are protected. Allocation is by qualified CP type name
and excludes ABSTRACT and LIMITED types, as in the original adapter.
Unknown names do not permit construction of arbitrary Java classes.
Module globals and parameterless commands are supported by LookupPath.
The headless command interpreter uses Meta.Invoke and separate procedure
signature metadata from the same exported symbols. Dialog.cp supplies
the original CallHook contract; StdInterpreter.cp implements its parser
and installs the hook. O3bbStartup.InitHosts explicitly installs it on
the JVM (which initializes classes lazily).

This is not the complete BlackBox Meta or Dialog API. Individual parameter
introspection, native addresses, dynamic OCF loading/unloading, GUI
message localization and the Views deposit queue are not implemented.

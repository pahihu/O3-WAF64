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
This is not yet a complete BlackBox Meta implementation: module globals,
commands, compilation dates, anonymous root arrays and types absent from
exported symbols are not supported.

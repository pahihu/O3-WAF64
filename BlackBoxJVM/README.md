# Reusable headless BlackBox compatibility layer

Place independently reusable CP compatibility modules in Mod. Implement only
the original non-GUI contracts actually needed by O3, preserving names and
semantics rather than fabricating empty stubs. The JVM owns memory management;
do not copy native pointer layouts or SYSTEM address tricks. Use Java APIs
for platform services where necessary. This directory is reserved in the
initial foundation milestone; no compatibility modules are claimed yet.

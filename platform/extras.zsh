# What the Linux build takes beyond src/ and SynthLib/src/. Sourced by SynthLib's do-linux-app; Windows has tools/do-windows.
# SYNTHLIB_PLUGIN_BUILD: the drawing without a GLFW window
EXTRA_SOURCES=($SL/plugin/synthlibPanelViewX11.c $SL/plugin/synthlibDropX11.c $SL/plugin/synthlibLog.c)
EXTRA_INCLUDES=(-I$SL/plugin)
EXTRA=(-DSYNTHLIB_PLUGIN_BUILD=1 -DCI_VERSION_STRING=SYNTHLIB_VERSION_STRING
       "-DCI_CATALOGUE_FILE=\"$ROOT/Resources/catalogue.txt\"" "-DCI_ICON_FILE=\"$ROOT/platform/linux/icon64.argb\"")

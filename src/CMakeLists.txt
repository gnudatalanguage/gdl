set(SOURCES
CFMTLexer.cpp
FMTIn.cpp
FMTLexer.cpp
FMTOut.cpp
FMTParser.cpp
GDLInterpreter.cpp
GDLLexer.cpp
GDLParser.cpp
GDLTreeParser.cpp
datatypes.cpp
)
 
if(NOT ONE_DATAFILE)
message(STATUS "Using Splitted datatypes.cpp.")
set(SOURCES
${SOURCES}
basic_op.cpp
basic_op_new.cpp
basic_op_add.cpp
basic_op_sub.cpp
basic_op_mult.cpp
basic_op_div.cpp
default_io.cpp
ifmt.cpp
ofmt.cpp
)
endif(NOT ONE_DATAFILE)

set (SOURCES
${SOURCES}
convol.cpp #long
convol2.cpp #long
smooth.cpp   #long also
getas.cpp
datatypes_minmax.cpp
allix.cpp
arrayindex.cpp
assocdata.cpp
basegdl.cpp
basic_fun.cpp
basic_fun_cl.cpp
basic_fun_jmg.cpp
calendar.cpp
color.cpp
convert2.cpp
dcommon.cpp
dcompiler.cpp
dialog.cpp
dinterpreter.cpp
dnode.cpp
dpro.cpp
dstructdesc.cpp
dstructfactory.cxx
dstructgdl.cpp
dvar.cpp
eigenvalues_solvers.cpp
envt.cpp
errorfunctions.cpp
extrat.cpp
exists_fun.cpp
faddeeva/Faddeeva.cc
fftw.cpp
file.cpp
fmtnode.cpp
gdl2gdl.cpp
gdlarray.cpp
gdleventhandler.cpp
gdlexception.cpp
gdlfpexceptions.cpp
gdlgstream.cpp
)

if(NOT WIN32)
set(SOURCES
${SOURCES}
gdlxstream.cpp
shm.cpp
)
endif(NOT WIN32)

set(SOURCES
${SOURCES}
gdljournal.cpp
gdlhelp.cpp
gdlpsstream.cpp
gdlsvgstream.cpp
gdlwidget.cpp
gdlwidgeteventhandler.cpp
gdlwxstream.cpp
gdlzstream.cpp
getfmtast.cpp
graphicsdevice.cpp
basic_pro.cpp
basic_pro_jmg.cpp
brent.cpp #as DLM test 
grib.cpp
gsl_fun.cpp
gsl_matrix.cpp
gzstream.hpp
hash.cpp
hdf5_fun.cpp
hdf_fun.cpp
hdf_pro.cpp
histogram.cpp
image.cpp
initct.cpp
initsysvar.cpp
interpolate.cpp
interpol.cpp
io.cpp
labelregion.cpp
lapack.cpp
least_squares.cpp
libinit.cpp
libinit_ac.cpp
libinit_cl.cpp
libinit_gm.cpp
libinit_errorfunctions.cpp
libinit_jmg.cpp
libinit_mes.cpp
libinit_ng.cpp
libinit_jp.cpp
libinit_exists.cpp
linearprogramming.cpp
list.cpp
magick_cl.cpp
math_fun.cpp
math_fun_ac.cpp
math_fun_gm.cpp
math_fun_jmg.cpp
math_fun_ng.cpp
math_utl.cpp
matrix_cholesky.cpp
matrix_invert.cpp
mpi.cpp
ncdf_att_cl.cpp
ncdf_cl.cpp
ncdf_dim_cl.cpp
ncdf_var_cl.cpp
ncdf4_group.cpp
newprognode.cpp
nullgdl.cpp
objects.cpp
overload.cpp
plotting_axis.cpp
plotting_contour.cpp
plotting_convert_coord.cpp
plotting_cursor.cpp
plotting_device.cpp
plotting_erase.cpp
plotting_image.cpp
plotting_misc.cpp
plotting_oplot.cpp
plotting_plot.cpp
plotting_plots.cpp
plotting_polyfill.cpp
plotting_shade_surf.cpp
plotting_surface.cpp
plotting_windows.cpp
plotting_xyouts.cpp
plotting.cpp
poly_2d.cpp
polynomial_roots.cpp
print.cpp
print_tree.cpp
prognode.cpp
prognode_lexpr.cpp
prognodeexpr.cpp
projections.cpp
randomgenerators.cpp
read.cpp
saverestore.cpp
semshm.cpp
sorting.cpp
sparse_matrix.cpp
str.cpp
terminfo.cpp
tiff.cxx
triangulation.cpp
typetraits.cpp
value_locate.cpp
where.cpp
widget.cpp
)
if(USE_SHAPELIB)
set(SOURCES
${SOURCES}
Shapefiles.cpp
)
endif(USE_SHAPELIB)
if(USE_EXPAT)
set (SOURCES
${SOURCES}
sax.cpp
)
endif(USE_EXPAT)
if(HAVE_QHULL)
set (SOURCES
${SOURCES}
qhull.cpp
)
endif(HAVE_QHULL)

if(WIN32)
set(SOURCES
${SOURCES}
gdl.rc
)
endif(WIN32)

if(HAVE_LIBWXWIDGETS AND WIN32)
find_file(WX_RC wx.rc HINTS ${wxWidgets_INCLUDE_DIRS} PATH_SUFFIXES wx/msw)
set(SOURCES
${SOURCES}
${WX_RC}
)
endif(HAVE_LIBWXWIDGETS AND WIN32)
set_source_files_properties(magick_cl.cpp PROPERTIES COMPILE_FLAGS -Wno-deprecated-declarations)
set_source_files_properties(libinit_cl.cpp PROPERTIES COMPILE_FLAGS -Wno-deprecated-declarations)

# Keep Horner and interpolation consistent across CPUs with and without FMA.
# Contracting a multiply and add can move a coordinate across the MISSING
# boundary or change an integer blend after truncation. See horner() and
# the LONG bilinear rounding check in test_poly2d_polynomial.pro.
if(MSVC)
  set_property(SOURCE poly_2d.cpp APPEND PROPERTY COMPILE_OPTIONS /fp:strict)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  # GCC's LTO step may re-enable contraction at link time.
  set_property(SOURCE poly_2d.cpp APPEND PROPERTY COMPILE_OPTIONS -ffp-contract=off -fno-lto)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
  set_property(SOURCE poly_2d.cpp APPEND PROPERTY COMPILE_OPTIONS -ffp-contract=off)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND
   CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
  include(GdlCheckComplexConversion)
  gdl_check_complex_conversion()
endif()

#whereami
add_library(whereami STATIC ${CMAKE_SOURCE_DIR}/src/whereami/src/whereami.c)
add_subdirectory(antlr)
add_subdirectory(plplot)
add_subdirectory(dlm)

include_directories(${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/antlr ${CMAKE_BINARY_DIR}/src ${CMAKE_SOURCE_DIR}/src/whereami/src ${CMAKE_BINARY_DIR})
link_directories(${LINK_DIRECTORIES})

if(PYTHON_MODULE) #GDL.so
	add_library(gdl SHARED ${SOURCES})
	SET_TARGET_PROPERTIES(gdl PROPERTIES PREFIX "")
	SET_TARGET_PROPERTIES(gdl PROPERTIES OUTPUT_NAME GDL)
	SET_TARGET_PROPERTIES(gdl PROPERTIES NO_SONAME TRUE)
        SET_TARGET_PROPERTIES(gdl PROPERTIES SUFFIX ".so") # e.g. Mac defaults to .dylib which is not looked for by Python
else(PYTHON_MODULE) #GDL.so
## should permit gdl (exe) to export its symbols, necessary for linkimage and DLM
## BUT DOES NOT WORK LIKE THAT!!
##    set (CMAKE_SHARED_LIBRARY_ENABLE_EXPORTS true)
	set(SOURCES ${SOURCES} gdl.cpp)
	add_executable(gdl ${SOURCES})
## use this in conjunction with -fvisibility=hidden below, but complicated to make work.
#   set_target_properties(gdl PROPERTIES CXX_VISIBILITY_PRESET hidden)
#   set_target_properties(gdl PROPERTIES C_VISIBILITY_PRESET hidden)
endif(PYTHON_MODULE)

if(USE_SYSTEM_DSFMT)
    find_path(DSFMT_INCLUDE_DIR dSFMT.h PATH_SUFFIXES dSFMT)
    find_library(DSFMT_LIBRARY NAMES dSFMT-19937 dSFMT)
    if(NOT DSFMT_INCLUDE_DIR OR NOT DSFMT_LIBRARY)
        message(FATAL_ERROR "USE_SYSTEM_DSFMT requires the dSFMT headers and library (MEXP 19937)")
    endif()
    include(CMakePushCheckState)
    include(CheckCXXSourceRuns)
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_LIBRARIES "${DSFMT_LIBRARY}")
    # Initialization checks MEXP. Exercise generation too, since a library
    # built for the wrong byte order can still initialize successfully.
    # Recheck in case the library was replaced or the selection changed.
    unset(DSFMT_MEXP_19937 CACHE)
    check_cxx_source_runs("
        #define DSFMT_MEXP 19937
        #include \"${DSFMT_INCLUDE_DIR}/dSFMT.h\"
        int main() {
            alignas(16) dsfmt_t state;
            dsfmt_init_gen_rand(&state, 0);
            // First two [1, 2) values from dSFMT.19937.out.txt at full precision.
            return dsfmt_genrand_close1_open2(&state) != 1.0305810267693745 ||
                   dsfmt_genrand_close1_open2(&state) != 1.2131403200670121;
        }
    " DSFMT_MEXP_19937)
    cmake_pop_check_state()
    if(NOT DSFMT_MEXP_19937 STREQUAL "1")
        message(FATAL_ERROR "Could not verify dSFMT-19937 output for ${DSFMT_LIBRARY}. "
                            "Select a compatible DSFMT_LIBRARY or use -DUSE_SYSTEM_DSFMT=OFF.")
    endif()
    message(STATUS "Found dSFMT: ${DSFMT_LIBRARY} (headers: ${DSFMT_INCLUDE_DIR}, MEXP 19937)")
    # Other dependencies can add a different dSFMT.h to the include path.
    set_property(SOURCE randomgenerators.cpp APPEND PROPERTY COMPILE_DEFINITIONS
                 "GDL_DSFMT_HEADER=\"${DSFMT_INCLUDE_DIR}/dSFMT.h\"")
    target_link_libraries(gdl ${DSFMT_LIBRARY})
else()
    target_sources(gdl PRIVATE dSFMT/dSFMT.c)
endif()

add_dependencies(gdl plplot antlr whereami) # be sure that antlr is built before gdl
target_link_libraries(gdl plplot antlr whereami) # link antlr against gdl. added librt for mmap (unix only, not osx, apparently)
if(TARGET Eigen3::Eigen)
	target_link_libraries(gdl Eigen3::Eigen)
endif()
if (MINGW)
target_link_libraries(gdl ws2_32)
target_link_options(gdl PRIVATE "-Wl,--stack,8388608")
endif (MINGW)
if (NOT APPLE AND NOT OSX AND NOT MINGW)
target_link_libraries(gdl rt) # link antlr against gdl. added librt for mmap (unix only, not osx, apparently)
endif (NOT APPLE AND NOT OSX AND NOT MINGW)

target_link_libraries(gdl ${LIBRARIES})

add_definitions(-DHAVE_CONFIG_H)

# Workaround MinGW build problem: force problematic large file to be optimized to prevent string table overflow error
# see also: https://github.com/assimp/assimp/pull/2418/files
if ((MINGW) AND (CMAKE_BUILD_TYPE MATCHES Debug))
	message("-- Applying MinGW basic_op.cpp Debug Workaround")
	set_source_files_properties(basic_op.cpp PROPERTIES COMPILE_OPTIONS "-Os")
endif()

if(PYTHON_MODULE)
        find_package( PythonInterp ${PYTHONVERSION} REQUIRED )
	execute_process(COMMAND ${PYTHON_EXECUTABLE} -c
		"import site, sys; sys.stdout.write(site.PREFIXES[-1])"
			OUTPUT_VARIABLE PYTHON_PREFIX)
	file( TO_CMAKE_PATH "${PYTHON_PREFIX}" PYTHON_PREFIX)
        execute_process(COMMAND ${PYTHON_EXECUTABLE} -c
		"import site, sys; sys.stdout.write(site.getsitepackages()[-1])"
			OUTPUT_VARIABLE PYTHON_SITE_DIR)
	file( TO_CMAKE_PATH "${PYTHON_SITE_DIR}" PYTHON_SITE_DIR )
	string( REGEX REPLACE "^${PYTHON_PREFIX}/" ""
	       PYTHON_SITE_DIR "${PYTHON_SITE_DIR}")
	install(TARGETS gdl DESTINATION ${PYTHON_SITE_DIR})
else(PYTHON_MODULE)
	install(TARGETS gdl DESTINATION ${CMAKE_INSTALL_PREFIX}/bin)
	set_target_properties(gdl PROPERTIES INSTALL_RPATH_USE_LINK_PATH TRUE)
endif(PYTHON_MODULE)
# For OSX (only?), when target gdl is built, a symlink will be created passing gdl as libidl.dylib
# Just adding "export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:${CMAKE_INSTALL_PREFIX}/bin"
# makes it possible to get genuine IDL DLM (.so) files to work with GDL, without recompilation, as sometimes they
# specifically look for a  "libidl.dylib". (not to be counfounded with libIDL.dylib) 
if (NOT APPLE AND NOT OSX AND NOT MINGW)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--export-dynamic") # -fvisibility=hidden 
endif()
if((APPLE OR OSX) AND NOT PYTHON_MODULE)
    # DLMs and native LINKIMAGE modules resolve symbols from the executable.
    # Keep those globals available even with LTO or dead stripping enabled.
    target_link_options(gdl PRIVATE "LINKER:-export_dynamic")
endif()
if (MINGW )
  #set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--export-all-symbols")
endif()

install(DIRECTORY ${CMAKE_SOURCE_DIR}/src/pro/ DESTINATION ${CMAKE_INSTALL_PREFIX}/${GDL_DATA_DIR}/lib
	PATTERN CVS EXCLUDE
	PATTERN checks EXCLUDE
	PATTERN Makefile* EXCLUDE
	PATTERN UrgentNeed.txt EXCLUDE)

install(DIRECTORY ${CMAKE_SOURCE_DIR}/resource DESTINATION ${CMAKE_INSTALL_PREFIX}/${GDL_DATA_DIR}
	PATTERN CVS EXCLUDE
	PATTERN checks EXCLUDE
	PATTERN Makefile* EXCLUDE
	PATTERN UrgentNeed.txt EXCLUDE)

install(DIRECTORY DESTINATION ${CMAKE_INSTALL_PREFIX}/${GDL_DATA_DIR}/dlm )
if (APPLE OR OSX )
INSTALL(CODE "execute_process( COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/bin/gdl ${CMAKE_INSTALL_PREFIX}/bin/libidl${CMAKE_SHARED_LIBRARY_SUFFIX})" )
install(CODE "message(\"-- Created symlink: ${CMAKE_INSTALL_PREFIX}/bin/gdl  -> ${CMAKE_INSTALL_PREFIX}/bin/libidl${CMAKE_SHARED_LIBRARY_SUFFIX}\")")
endif()


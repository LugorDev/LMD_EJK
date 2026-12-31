# Mongoose 7.13 from taysta/TaystJK 5864c0042e8422c00e2d7dddfa9624ff2cc4d72f.
add_library(lmd_mongoose STATIC mongoose.c)
target_include_directories(lmd_mongoose PUBLIC include)
target_compile_definitions(lmd_mongoose PUBLIC MG_IO_SIZE=65536 MG_ENABLE_LOG=0)
set_target_properties(lmd_mongoose PROPERTIES POSITION_INDEPENDENT_CODE ON FOLDER libs)

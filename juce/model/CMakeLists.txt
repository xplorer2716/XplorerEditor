# xpl_model layer library: Xpander tone, parameters, SysEx I/O [RQ-MOD, ADR-JUC-002]
add_library(xpl_model STATIC
    src/LibraryInfo.cpp
    src/XpanderMultiPatch.cpp
    src/XpanderParameter.cpp
    src/XpanderSinglePatch.cpp
    src/XpanderTone.cpp
    src/XpanderToneModulationMatrix.cpp
    src/XpanderToneIO.cpp)
target_include_directories(xpl_model PUBLIC include)
target_link_libraries(xpl_model PUBLIC xpl_framework PRIVATE xpl::warnings)

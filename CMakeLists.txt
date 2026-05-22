Project (usmcrack)
CMake_Minimum_Required (VERSION 2.8)

Set (CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/")

set(ADDITIONAL_INCLUDES )
set(ADDITIONAL_LIBRARIES )

Add_Executable (usmcrack
	BitReader.cpp BitReader.h
	main.cpp main.h
	TestUsmVideoBlocks.cpp TestUsmVideoBlocks.h
	UsmBlockInfo.cpp UsmBlockInfo.h
	UsmVideoDecrypt.cpp UsmVideoDecrypt.h
	util.h
)

Target_Include_Directories (usmcrack PUBLIC
	${ADDITIONAL_INCLUDES}
)

Target_Link_Libraries (usmcrack
	${ADDITIONAL_LIBRARIES}
)

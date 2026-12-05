ADD_LIBRARY(vangers_core STATIC
	shop.cpp
	trade_rules.cpp
)

TARGET_INCLUDE_DIRECTORIES(vangers_core PUBLIC
	"${PROJECT_SOURCE_DIR}/src"
)

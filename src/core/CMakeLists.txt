ADD_LIBRARY(vangers_core STATIC
	inventory.cpp
	mech_trade.cpp
	shop.cpp
	trade_rules.cpp
	universe.cpp
)

TARGET_INCLUDE_DIRECTORIES(vangers_core PUBLIC
	"${PROJECT_SOURCE_DIR}/src"
)

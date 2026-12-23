#memoria_test_support — native/ の単体テストが共に使う枠 (test.hpp と main())
add_library(memoria_test_support OBJECT main.cpp)
target_include_directories(memoria_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
memoria_native_target_defaults(memoria_test_support)

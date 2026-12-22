cmake_minimum_required(VERSION 3.16)

project(course VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Widgets PrintSupport)

qt_standard_project_setup(REQUIRES 6.8)

set(CORE_SOURCES
    headers/Enums.h
    headers/FlowerItem.h
    headers/QrGenerator.h
    src/QrGenerator.cpp
    headers/exceptions/ShopException.h
    src/exceptions/ShopException.cpp
    headers/exceptions/ValidationException.h
    src/exceptions/ValidationException.cpp
    headers/exceptions/StockException.h
    src/exceptions/StockException.cpp
    headers/exceptions/OrderException.h
    src/exceptions/OrderException.cpp
    headers/Person.h
    src/Person.cpp
    headers/Employee.h
    src/Employee.cpp
    headers/Supplier.h
    src/Supplier.cpp
    headers/Client.h
    src/Client.cpp
    headers/ProductItem.h
    src/ProductItem.cpp
    headers/Plant.h
    src/Plant.cpp
    headers/Arrangement.h
    src/Arrangement.cpp
    headers/Accessory.h
    src/Accessory.cpp
    headers/Catalog.h
    src/Catalog.cpp
    headers/Repository.h
    headers/Order.h
    src/Order.cpp
    headers/FlowerShopManager.h
    src/FlowerShopManager.cpp
)

qt_add_executable(appcourse
    src/main.cpp
    ${CORE_SOURCES}
)

target_compile_definitions(appcourse
    PRIVATE COURSE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

target_include_directories(appcourse
    PRIVATE headers
)

qt_add_qml_module(appcourse
    URI course
    SOURCES
        headers/ShopBridge.h
        src/ShopBridge.cpp
    QML_FILES
        Main.qml
)

target_link_libraries(appcourse
    PRIVATE Qt6::Quick Qt6::Widgets Qt6::PrintSupport
)

file(MAKE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/images")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/images/qr_labels")

enable_testing()
add_executable(course_core_tests
    tests/core_tests.cpp
    ${CORE_SOURCES}
)
target_include_directories(course_core_tests PRIVATE headers)
target_link_libraries(course_core_tests PRIVATE Qt6::Core Qt6::Gui)
add_test(NAME course_core_tests COMMAND course_core_tests)

include(GNUInstallDirs)
install(TARGETS appcourse
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

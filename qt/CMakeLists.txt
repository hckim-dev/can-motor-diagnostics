cmake_minimum_required(VERSION 3.19)
project(qt LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Widgets)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

set(dashboard_sources
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    rpmplot.cpp
    rpmplot.h
    observedstate.cpp
    observedstate.h
    tcpobserver.cpp
    tcpobserver.h
    offline.qrc
)

qt_add_executable(qt WIN32 MACOSX_BUNDLE main.cpp ${dashboard_sources})

target_link_libraries(qt
    PRIVATE
        Qt::Core
        Qt::Network
        Qt::Widgets
)

install(TARGETS qt
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET qt
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

option(CAN_DO_BUILD_QT_CHECKS "Build the Qt dashboard checks" OFF)
if(CAN_DO_BUILD_QT_CHECKS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()

    qt_add_executable(offline_dashboard_check tests/offline_dashboard_check.cpp ${dashboard_sources})
    target_link_libraries(offline_dashboard_check PRIVATE Qt::Network Qt::Widgets Qt::Test)

    qt_add_executable(tcp_dashboard_check tests/tcp_dashboard_check.cpp ${dashboard_sources})
    target_link_libraries(tcp_dashboard_check PRIVATE Qt::Network Qt::Widgets Qt::Test)

    add_test(
        NAME tcp_dashboard
        COMMAND tcp_dashboard_check -o tcp_dashboard.log,txt
            framesAndRecovery
            verdictAcrossBackendSessions
            independentlyReportedFaultAndEstop
            frameLimitsAndValidation
            partialSamplesAndGraph
            verdictSurvivesEventHistoryLimit
            armCommandAndBackendState
            fpgaBatchProgress
            liveMeasurementTextFits
            liveControlsFitCompactView
            invalidRpmDoesNotStart
            virtualStartStopAndReconnect
            stopConfirmationOrder
            readOnlyOverridesProfile
            rejectsCommandBeforeExpiryTimerRuns
            commandPreconditions
    )
    set_tests_properties(tcp_dashboard PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1")

    foreach(scale IN ITEMS 1 1.25)
        add_test(NAME offline_dashboard_${scale}
            COMMAND offline_dashboard_check -o offline_dashboard_${scale}.log,txt)
        set_tests_properties(offline_dashboard_${scale} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${scale}")
    endforeach()
endif()

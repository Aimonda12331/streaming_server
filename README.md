project_name/
│── CMakeLists.txt        # cấu hình build chính (hoặc Makefile)
│── README.md             # mô tả dự án
│── docs/                 # tài liệu, thiết kế, sơ đồ
│
│── include/              # header file public (API của project)
│   ├── module1.h
│   ├── module2.h
│   └── project_config.h
│
│── src/                  # code chính (implementation)
│   ├── main.c (hoặc main.cpp)
│   ├── module1.c
│   └── module2.c
│
│── drivers/              # driver / abstraction layer cho Linux
│   ├── gpio_driver.c
│   └── uart_driver.c
│
│── lib/                  # thư viện ngoài (third-party)
│   └── some_lib/
│
│── tests/                # unit test, integration test
│   ├── CMakeLists.txt
│   └── test_module1.c
|
|__utils/                 #Ghi log, debug, xử lý lỗi
|   |
│
│── cmake/                # module cmake bổ sung (FindXXX.cmake)
│
│── scripts/              # script tiện ích (build.sh, run.sh, flash.sh)
│
│── build/                # thư mục sinh ra khi build (không commit git)
│
│── .gitignore            # bỏ qua build/, file tạm

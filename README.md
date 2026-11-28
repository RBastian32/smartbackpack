# Smart Backpack Lab

Start in `src/main.cpp`. This lab uses **ESP-IDF**, Espressif's own C/C++ SDK, instead of the Arduino framework. Your program starts in `app_main()`. Your first exercise is to print one message from `app_main()`. Before building, predict what happens after `app_main()` returns.

Open the Herdr space with `./open-herdr.command` while Herdr is running. The left pane opens `src/main.cpp` in Neovim with GitHub Copilot suggestions (Tab accepts, Alt-\ toggles them). Press Control+S to save and Control+Q to quit; use `nvim src/main.cpp` to reopen it. The pane below it is the build and serial-monitor shell, and the Guide tab shows this README and `LEARNING_GUIDE.md`. Use the right pane for questions and code review. The tutor starts in read-only mode and reads the project instructions in `AGENTS.md`.

Run `./pio run` to compile. Once the board is connected and you're ready to flash your own code, run `./pio run -t upload`, then `./pio device monitor`. Press Control+C to exit the monitor.

Read `LEARNING_GUIDE.md` for the milestones, starting with logging and ending with a BME280 driver you write from the datasheet. The original project in `../smart backpack` (Arduino) has board and BME280 examples plus component projects for the IMU, GPS, display, current sensor, heartbeat sensor, and integrated modes; use it for wiring and expected behaviour. The Arduino version of this lab is saved in `archive/arduino-starter/`.
# smartbackpack

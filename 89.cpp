#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <sstream>
#include <iomanip>
#include <atomic>
#include <ctime>

#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
#else
    #include <X11/Xlib.h>
    #include <X11/extensions/XTest.h>
    #include <X11/keysym.h>
    #include <termios.h>
    #include <unistd.h>
    #include <fcntl.h>
#endif

// Event types
enum class EventType {
    MOUSE_MOVE,
    MOUSE_LEFT_DOWN,
    MOUSE_LEFT_UP,
    MOUSE_RIGHT_DOWN,
    MOUSE_RIGHT_UP,
    MOUSE_MIDDLE_DOWN,
    MOUSE_MIDDLE_UP,
    MOUSE_WHEEL,
    KEY_DOWN,
    KEY_UP,
    DELAY,
    TEXT_INPUT
};

// Action event structure
struct ActionEvent {
    EventType type;
    int x;              // Mouse X coordinate or key code
    int y;              // Mouse Y coordinate or wheel delta
    int data;           // Additional data
    std::string text;   // For text input events
    long long timestamp; // Timestamp in milliseconds
    
    ActionEvent(EventType t = EventType::DELAY, int px = 0, int py = 0, 
                int d = 0, const std::string& txt = "")
        : type(t), x(px), y(py), data(d), text(txt) {
        timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
};

class ActionRecorder {
private:
    std::vector<ActionEvent> events;
    std::atomic<bool> recording;
    std::atomic<bool> playing;
    std::string filename;
    long long startTime;
    
#ifdef _WIN32
    HHOOK mouseHook;
    HHOOK keyboardHook;
    
    static ActionRecorder* instance;
    
    static LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
        if (nCode >= 0 && instance && instance->recording) {
            MSLLHOOKSTRUCT* mouseStruct = (MSLLHOOKSTRUCT*)lParam;
            
            switch (wParam) {
                case WM_MOUSEMOVE:
                    instance->addEvent(EventType::MOUSE_MOVE, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_LBUTTONDOWN:
                    instance->addEvent(EventType::MOUSE_LEFT_DOWN, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_LBUTTONUP:
                    instance->addEvent(EventType::MOUSE_LEFT_UP, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_RBUTTONDOWN:
                    instance->addEvent(EventType::MOUSE_RIGHT_DOWN, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_RBUTTONUP:
                    instance->addEvent(EventType::MOUSE_RIGHT_UP, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_MBUTTONDOWN:
                    instance->addEvent(EventType::MOUSE_MIDDLE_DOWN, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_MBUTTONUP:
                    instance->addEvent(EventType::MOUSE_MIDDLE_UP, 
                                     mouseStruct->pt.x, mouseStruct->pt.y);
                    break;
                case WM_MOUSEWHEEL:
                    instance->addEvent(EventType::MOUSE_WHEEL, 
                                     mouseStruct->pt.x, mouseStruct->pt.y,
                                     GET_WHEEL_DELTA_WPARAM(mouseStruct->mouseData));
                    break;
            }
        }
        return CallNextHookEx(instance->mouseHook, nCode, wParam, lParam);
    }
    
    static LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
        if (nCode >= 0 && instance && instance->recording) {
            KBDLLHOOKSTRUCT* keyStruct = (KBDLLHOOKSTRUCT*)lParam;
            
            if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                instance->addEvent(EventType::KEY_DOWN, keyStruct->vkCode, 0);
            } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                instance->addEvent(EventType::KEY_UP, keyStruct->vkCode, 0);
            }
        }
        return CallNextHookEx(instance->keyboardHook, nCode, wParam, lParam);
    }
#endif
    
    std::string eventTypeToString(EventType type) {
        switch (type) {
            case EventType::MOUSE_MOVE: return "MOUSE_MOVE";
            case EventType::MOUSE_LEFT_DOWN: return "MOUSE_LEFT_DOWN";
            case EventType::MOUSE_LEFT_UP: return "MOUSE_LEFT_UP";
            case EventType::MOUSE_RIGHT_DOWN: return "MOUSE_RIGHT_DOWN";
            case EventType::MOUSE_RIGHT_UP: return "MOUSE_RIGHT_UP";
            case EventType::MOUSE_MIDDLE_DOWN: return "MOUSE_MIDDLE_DOWN";
            case EventType::MOUSE_MIDDLE_UP: return "MOUSE_MIDDLE_UP";
            case EventType::MOUSE_WHEEL: return "MOUSE_WHEEL";
            case EventType::KEY_DOWN: return "KEY_DOWN";
            case EventType::KEY_UP: return "KEY_UP";
            case EventType::DELAY: return "DELAY";
            case EventType::TEXT_INPUT: return "TEXT_INPUT";
            default: return "UNKNOWN";
        }
    }
    
    EventType stringToEventType(const std::string& str) {
        if (str == "MOUSE_MOVE") return EventType::MOUSE_MOVE;
        if (str == "MOUSE_LEFT_DOWN") return EventType::MOUSE_LEFT_DOWN;
        if (str == "MOUSE_LEFT_UP") return EventType::MOUSE_LEFT_UP;
        if (str == "MOUSE_RIGHT_DOWN") return EventType::MOUSE_RIGHT_DOWN;
        if (str == "MOUSE_RIGHT_UP") return EventType::MOUSE_RIGHT_UP;
        if (str == "MOUSE_MIDDLE_DOWN") return EventType::MOUSE_MIDDLE_DOWN;
        if (str == "MOUSE_MIDDLE_UP") return EventType::MOUSE_MIDDLE_UP;
        if (str == "MOUSE_WHEEL") return EventType::MOUSE_WHEEL;
        if (str == "KEY_DOWN") return EventType::KEY_DOWN;
        if (str == "KEY_UP") return EventType::KEY_UP;
        if (str == "DELAY") return EventType::DELAY;
        if (str == "TEXT_INPUT") return EventType::TEXT_INPUT;
        return EventType::DELAY;
    }
    
    void addEvent(EventType type, int x = 0, int y = 0, int data = 0, 
                  const std::string& text = "") {
        if (!recording) return;
        
        ActionEvent event(type, x, y, data, text);
        events.push_back(event);
    }
    
    void simulateMouseMove(int x, int y) {
#ifdef _WIN32
        SetCursorPos(x, y);
#else
        Display* display = XOpenDisplay(nullptr);
        if (display) {
            XWarpPointer(display, None, DefaultRootWindow(display), 0, 0, 0, 0, x, y);
            XFlush(display);
            XCloseDisplay(display);
        }
#endif
    }
    
    void simulateMouseClick(EventType type, int x, int y) {
#ifdef _WIN32
        SetCursorPos(x, y);
        INPUT input = {0};
        input.type = INPUT_MOUSE;
        
        switch (type) {
            case EventType::MOUSE_LEFT_DOWN:
                input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
                break;
            case EventType::MOUSE_LEFT_UP:
                input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
                break;
            case EventType::MOUSE_RIGHT_DOWN:
                input.mi.dwFlags = MOUSEEVENTF_RIGHTDOWN;
                break;
            case EventType::MOUSE_RIGHT_UP:
                input.mi.dwFlags = MOUSEEVENTF_RIGHTUP;
                break;
            case EventType::MOUSE_MIDDLE_DOWN:
                input.mi.dwFlags = MOUSEEVENTF_MIDDLEDOWN;
                break;
            case EventType::MOUSE_MIDDLE_UP:
                input.mi.dwFlags = MOUSEEVENTF_MIDDLEUP;
                break;
            default:
                return;
        }
        
        SendInput(1, &input, sizeof(INPUT));
#else
        Display* display = XOpenDisplay(nullptr);
        if (display) {
            XWarpPointer(display, None, DefaultRootWindow(display), 0, 0, 0, 0, x, y);
            
            unsigned int button = 1;
            if (type == EventType::MOUSE_RIGHT_DOWN || type == EventType::MOUSE_RIGHT_UP) {
                button = 3;
            } else if (type == EventType::MOUSE_MIDDLE_DOWN || type == EventType::MOUSE_MIDDLE_UP) {
                button = 2;
            }
            
            bool isPress = (type == EventType::MOUSE_LEFT_DOWN || 
                          type == EventType::MOUSE_RIGHT_DOWN || 
                          type == EventType::MOUSE_MIDDLE_DOWN);
            
            XTestFakeButtonEvent(display, button, isPress, CurrentTime);
            XFlush(display);
            XCloseDisplay(display);
        }
#endif
    }
    
    void simulateKeyPress(int keyCode, bool isDown) {
#ifdef _WIN32
        INPUT input = {0};
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = keyCode;
        input.ki.dwFlags = isDown ? 0 : KEYEVENTF_KEYUP;
        SendInput(1, &input, sizeof(INPUT));
#else
        Display* display = XOpenDisplay(nullptr);
        if (display) {
            KeyCode kc = XKeysymToKeycode(display, keyCode);
            XTestFakeKeyEvent(display, kc, isDown, CurrentTime);
            XFlush(display);
            XCloseDisplay(display);
        }
#endif
    }
    
    void simulateTextInput(const std::string& text) {
        for (char c : text) {
#ifdef _WIN32
            INPUT inputs[2] = {0};
            inputs[0].type = INPUT_KEYBOARD;
            inputs[0].ki.wVk = 0;
            inputs[0].ki.wScan = c;
            inputs[0].ki.dwFlags = KEYEVENTF_UNICODE;
            
            inputs[1].type = INPUT_KEYBOARD;
            inputs[1].ki.wVk = 0;
            inputs[1].ki.wScan = c;
            inputs[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
            
            SendInput(2, inputs, sizeof(INPUT));
#else
            // For Linux, you would need to convert characters to keysyms
            // This is a simplified version
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    
public:
    ActionRecorder(const std::string& file = "actions.txt")
        : filename(file), recording(false), playing(false), startTime(0) {
#ifdef _WIN32
        mouseHook = nullptr;
        keyboardHook = nullptr;
        instance = this;
#endif
    }
    
    ~ActionRecorder() {
        stopRecording();
    }
    
    void startRecording() {
        if (recording) {
            std::cout << "Already recording!" << std::endl;
            return;
        }
        
        events.clear();
        recording = true;
        startTime = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        
        std::cout << "Recording started. Press ESC to stop." << std::endl;
        
#ifdef _WIN32
        mouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseHookProc, nullptr, 0);
        keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardHookProc, nullptr, 0);
        
        MSG msg;
        while (recording && GetMessage(&msg, nullptr, 0, 0)) {
            if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
#else
        // For Linux, you would need to implement X11 event polling
        std::cout << "Press Enter to stop recording..." << std::endl;
        std::cin.get();
#endif
        
        stopRecording();
    }
    
    void stopRecording() {
        if (!recording) return;
        
        recording = false;
        
#ifdef _WIN32
        if (mouseHook) {
            UnhookWindowsHookEx(mouseHook);
            mouseHook = nullptr;
        }
        if (keyboardHook) {
            UnhookWindowsHookEx(keyboardHook);
            keyboardHook = nullptr;
        }
#endif
        
        std::cout << "Recording stopped. Captured " << events.size() << " events." << std::endl;
    }
    
    bool saveToFile(const std::string& file = "") {
        std::string saveFile = file.empty() ? filename : file;
        
        std::ofstream out(saveFile);
        if (!out.is_open()) {
            std::cerr << "Failed to open file for writing: " << saveFile << std::endl;
            return false;
        }
        
        out << "# Action Recording File" << std::endl;
        out << "# Format: TYPE X Y DATA TEXT TIMESTAMP" << std::endl;
        out << "# Total Events: " << events.size() << std::endl;
        
        auto now = std::time(nullptr);
        out << "# Created: " << std::ctime(&now);
        out << std::endl;
        
        for (const auto& event : events) {
            out << eventTypeToString(event.type) << " "
                << event.x << " "
                << event.y << " "
                << event.data << " "
                << "\"" << event.text << "\" "
                << event.timestamp << std::endl;
        }
        
        out.close();
        std::cout << "Saved " << events.size() << " events to " << saveFile << std::endl;
        return true;
    }
    
    bool loadFromFile(const std::string& file = "") {
        std::string loadFile = file.empty() ? filename : file;
        
        std::ifstream in(loadFile);
        if (!in.is_open()) {
            std::cerr << "Failed to open file for reading: " << loadFile << std::endl;
            return false;
        }
        
        events.clear();
        std::string line;
        
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            
            std::istringstream iss(line);
            std::string typeStr;
            int x, y, data;
            long long timestamp;
            std::string text;
            
            iss >> typeStr >> x >> y >> data;
            
            // Read text (may contain spaces, enclosed in quotes)
            std::string temp;
            while (iss >> temp) {
                if (temp[0] == '"') {
                    text = temp.substr(1);
                    if (temp.back() == '"') {
                        text.pop_back();
                        break;
                    }
                    while (iss >> temp) {
                        if (temp.back() == '"') {
                            temp.pop_back();
                            text += " " + temp;
                            break;
                        }
                        text += " " + temp;
                    }
                    break;
                }
            }
            
            iss >> timestamp;
            
            ActionEvent event(stringToEventType(typeStr), x, y, data, text);
            event.timestamp = timestamp;
            events.push_back(event);
        }
        
        in.close();
        std::cout << "Loaded " << events.size() << " events from " << loadFile << std::endl;
        return true;
    }
    
    void replay(double speedMultiplier = 1.0) {
        if (events.empty()) {
            std::cout << "No events to replay!" << std::endl;
            return;
        }
        
        if (playing) {
            std::cout << "Already playing!" << std::endl;
            return;
        }
        
        playing = true;
        std::cout << "Starting replay in 3 seconds..." << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(3));
        
        std::cout << "Replaying " << events.size() << " events at " 
                 << speedMultiplier << "x speed..." << std::endl;
        
        long long lastTimestamp = events[0].timestamp;
        
        for (size_t i = 0; i < events.size() && playing; i++) {
            const auto& event = events[i];
            
            // Calculate delay
            if (i > 0) {
                long long delay = event.timestamp - lastTimestamp;
                if (delay > 0) {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(static_cast<long long>(delay / speedMultiplier)));
                }
            }
            
            // Execute event
            switch (event.type) {
                case EventType::MOUSE_MOVE:
                    simulateMouseMove(event.x, event.y);
                    break;
                    
                case EventType::MOUSE_LEFT_DOWN:
                case EventType::MOUSE_LEFT_UP:
                case EventType::MOUSE_RIGHT_DOWN:
                case EventType::MOUSE_RIGHT_UP:
                case EventType::MOUSE_MIDDLE_DOWN:
                case EventType::MOUSE_MIDDLE_UP:
                    simulateMouseClick(event.type, event.x, event.y);
                    break;
                    
                case EventType::KEY_DOWN:
                    simulateKeyPress(event.x, true);
                    break;
                    
                case EventType::KEY_UP:
                    simulateKeyPress(event.x, false);
                    break;
                    
                case EventType::TEXT_INPUT:
                    simulateTextInput(event.text);
                    break;
                    
                case EventType::DELAY:
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(static_cast<long long>(event.x / speedMultiplier)));
                    break;
                    
                default:
                    break;
            }
            
            lastTimestamp = event.timestamp;
            
            if ((i + 1) % 100 == 0) {
                std::cout << "Progress: " << (i + 1) << "/" << events.size() << std::endl;
            }
        }
        
        playing = false;
        std::cout << "Replay completed!" << std::endl;
    }
    
    void stopReplay() {
        playing = false;
    }
    
    void printSummary() {
        std::cout << "\n=== Recording Summary ===" << std::endl;
        std::cout << "Total Events: " << events.size() << std::endl;
        
        int mouseEvents = 0, keyEvents = 0, otherEvents = 0;
        
        for (const auto& event : events) {
            if (event.type >= EventType::MOUSE_MOVE && event.type <= EventType::MOUSE_WHEEL) {
                mouseEvents++;
            } else if (event.type == EventType::KEY_DOWN || event.type == EventType::KEY_UP) {
                keyEvents++;
            } else {
                otherEvents++;
            }
        }
        
        std::cout << "Mouse Events: " << mouseEvents << std::endl;
        std::cout << "Keyboard Events: " << keyEvents << std::endl;
        std::cout << "Other Events: " << otherEvents << std::endl;
        
        if (!events.empty()) {
            long long duration = events.back().timestamp - events.front().timestamp;
            std::cout << "Duration: " << (duration / 1000.0) << " seconds" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    void addDelay(int milliseconds) {
        addEvent(EventType::DELAY, milliseconds, 0);
    }
    
    void addTextInput(const std::string& text) {
        addEvent(EventType::TEXT_INPUT, 0, 0, 0, text);
    }
    
    void addMouseClick(int x, int y, bool rightClick = false) {
        addEvent(rightClick ? EventType::MOUSE_RIGHT_DOWN : EventType::MOUSE_LEFT_DOWN, x, y);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        addEvent(rightClick ? EventType::MOUSE_RIGHT_UP : EventType::MOUSE_LEFT_UP, x, y);
    }
    
    size_t getEventCount() const {
        return events.size();
    }
    
    void clear() {
        events.clear();
        std::cout << "All events cleared." << std::endl;
    }
};

#ifdef _WIN32
ActionRecorder* ActionRecorder::instance = nullptr;
#endif

void demonstrateManualRecording() {
    std::cout << "=== Manual Recording Demo ===" << std::endl;
    
    ActionRecorder recorder("manual_demo.txt");
    
    std::cout << "Creating a sequence of actions..." << std::endl;
    
    // Simulate moving mouse to (100, 100)
    recorder.addEvent(EventType::MOUSE_MOVE, 100, 100);
    recorder.addDelay(500);
    
    // Simulate left click
    recorder.addMouseClick(100, 100);
    recorder.addDelay(1000);
    
    // Simulate typing text
    recorder.addTextInput("Hello World!");
    recorder.addDelay(500);
    
    // Simulate moving to another position
    recorder.addEvent(EventType::MOUSE_MOVE, 300, 200);
    recorder.addDelay(500);
    
    // Simulate right click
    recorder.addMouseClick(300, 200, true);
    
    recorder.printSummary();
    recorder.saveToFile();
    
    std::cout << "\nDo you want to replay this sequence? (y/n): ";
    char choice;
    std::cin >> choice;
    
    if (choice == 'y' || choice == 'Y') {
        recorder.replay();
    }
}

void showMenu() {
    std::cout << "\n=== Action Recorder Menu ===" << std::endl;
    std::cout << "1. Start Recording" << std::endl;
    std::cout << "2. Stop Recording" << std::endl;
    std::cout << "3. Save Recording" << std::endl;
    std::cout << "4. Load Recording" << std::endl;
    std::cout << "5. Replay Recording (1x speed)" << std::endl;
    std::cout << "6. Replay Recording (2x speed)" << std::endl;
    std::cout << "7. Replay Recording (0.5x speed)" << std::endl;
    std::cout << "8. Show Summary" << std::endl;
    std::cout << "9. Clear Events" << std::endl;
    std::cout << "10. Manual Demo" << std::endl;
    std::cout << "0. Exit" << std::endl;
    std::cout << "Choice: ";
}

int main() {
    std::cout << "=== Keyboard and Mouse Action Recorder ===" << std::endl;
    std::cout << "WARNING: This program can control your mouse and keyboard!" << std::endl;
    std::cout << "Use with caution and ensure you can stop it if needed." << std::endl;
    std::cout << std::endl;
    
    ActionRecorder recorder("recording.txt");
    
    int choice;
    std::string filename;
    
    while (true) {
        showMenu();
        std::cin >> choice;
        std::cin.ignore();
        
        switch (choice) {
            case 1:
                std::cout << "Starting recording..." << std::endl;
                std::thread([&recorder]() {
                    recorder.startRecording();
                }).detach();
                break;
                
            case 2:
                recorder.stopRecording();
                break;
                
            case 3:
                std::cout << "Enter filename (or press Enter for default): ";
                std::getline(std::cin, filename);
                recorder.saveToFile(filename.empty() ? "recording.txt" : filename);
                break;
                
            case 4:
                std::cout << "Enter filename (or press Enter for default): ";
                std::getline(std::cin, filename);
                recorder.loadFromFile(filename.empty() ? "recording.txt" : filename);
                break;
                
            case 5:
                recorder.replay(1.0);
                break;
                
            case 6:
                recorder.replay(2.0);
                break;
                
            case 7:
                recorder.replay(0.5);
                break;
                
            case 8:
                recorder.printSummary();
                break;
                
            case 9:
                recorder.clear();
                break;
                
            case 10:
                demonstrateManualRecording();
                break;
                
            case 0:
                std::cout << "Exiting..." << std::endl;
                return 0;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    return 0;
}
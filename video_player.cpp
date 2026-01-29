#include <opencv2/opencv.hpp>
#include <iostream>
#include <chrono>
#include <vector>
#include <numeric>
#include <queue>
#include <pthread.h>
#include <unistd.h>

// Thread-safe Queue
class FrameQueue {
private:
    std::queue<cv::Mat> queue;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool finished;

public:
    FrameQueue() {
        pthread_mutex_init(&mutex, NULL);
        pthread_cond_init(&cond, NULL);
        finished = false;
    }

    ~FrameQueue() {
        pthread_mutex_destroy(&mutex);
        pthread_cond_destroy(&cond);
    }

    void push(const cv::Mat& frame) {
        pthread_mutex_lock(&mutex);
        queue.push(frame);
        pthread_cond_signal(&cond); // Signal consumer
        pthread_mutex_unlock(&mutex);
    }

    bool pop(cv::Mat& frame) {
        pthread_mutex_lock(&mutex);
        while (queue.empty() && !finished) {
            pthread_cond_wait(&cond, &mutex);
        }
        
        if (queue.empty() && finished) {
            pthread_mutex_unlock(&mutex);
            return false;
        }

        frame = queue.front();
        queue.pop();
        pthread_mutex_unlock(&mutex);
        return true;
    }

    void setFinished() {
        pthread_mutex_lock(&mutex);
        finished = true;
        pthread_cond_broadcast(&cond); // Wake up all waiting threads
        pthread_mutex_unlock(&mutex);
    }
};

// Global queues for pipeline
FrameQueue q_capture_to_preprocess;
FrameQueue q_preprocess_to_process;
FrameQueue q_process_to_display;

// Global video source
cv::VideoCapture cap;
int frameCount = 0;
bool quit_requested = false;

// Profiling variables
double totalCaptureTime = 0;
double totalPreprocessTime = 0;
double totalProcessTime = 0;
double totalDrawTime = 0;
double totalDisplayTime = 0;

// Preprocessing function to resize frame
void preprocess(const cv::Mat& input, cv::Mat& output) {
    cv::resize(input, output, cv::Size(320, 320));
}

// Processing function to blur frame
void process(const cv::Mat& input, cv::Mat& output) {
    cv::GaussianBlur(input, output, cv::Size(5, 5), 0);
}

// Function to draw random bounding boxes
void drawboundingbox(cv::Mat& image) {
    int rows = image.rows;
    int cols = image.cols;
    
    // Draw 3 random bounding boxes
    for (int i = 0; i < 3; i++) {
        // Random block size (between 20 and 80)
        int w = rand() % 60 + 20;
        int h = rand() % 60 + 20;
        
        // Random position
        int x = rand() % (cols - w);
        int y = rand() % (rows - h);
        
        // Draw rectangle
        cv::rectangle(image, cv::Rect(x, y, w, h), cv::Scalar(0, 0, 255), 2);
    }
}

// Thread 1: Read frames from camera
void* capture_thread(void* arg) {
    std::cout << "Capture thread started." << std::endl;
    cv::Mat frame;
    while (!quit_requested) {
        auto start = std::chrono::high_resolution_clock::now();
        cap >> frame;
        auto end = std::chrono::high_resolution_clock::now();
        
        if (frame.empty()) {
            std::cout << "Capture thread: End of video" << std::endl;
            break;
        }
        totalCaptureTime += std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        q_capture_to_preprocess.push(frame.clone()); // Push independent copy
    }
    q_capture_to_preprocess.setFinished();
    return NULL;
}

// Thread 2: Run preprocess
void* preprocess_thread(void* arg) {
    std::cout << "Preprocess thread started." << std::endl;
    cv::Mat frame, output;
    while (q_capture_to_preprocess.pop(frame)) {
        if (quit_requested) break;
        
        auto start = std::chrono::high_resolution_clock::now();
        preprocess(frame, output);
        auto end = std::chrono::high_resolution_clock::now();
        
        totalPreprocessTime += std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        q_preprocess_to_process.push(output.clone());
    }
    q_preprocess_to_process.setFinished();
    return NULL;
}

// Thread 3: Run process (and draw bounding box)
void* process_thread(void* arg) {
    std::cout << "Process thread started." << std::endl;
    cv::Mat frame, output;
    while (q_preprocess_to_process.pop(frame)) {
        if (quit_requested) break;
        
        auto startProcess = std::chrono::high_resolution_clock::now();
        process(frame, output);
        auto endProcess = std::chrono::high_resolution_clock::now();
        
        auto startDraw = std::chrono::high_resolution_clock::now();
        drawboundingbox(output);
        auto endDraw = std::chrono::high_resolution_clock::now();
        
        totalProcessTime += std::chrono::duration_cast<std::chrono::microseconds>(endProcess - startProcess).count();
        totalDrawTime += std::chrono::duration_cast<std::chrono::microseconds>(endDraw - startDraw).count();
        
        q_process_to_display.push(output.clone());
    }
    q_process_to_display.setFinished();
    return NULL;
}

// Thread 4: Run display
void* display_thread(void* arg) {
    std::cout << "Display thread started." << std::endl;
    cv::Mat frame;
    
    // Create window in display thread (HighGUI often requires this or main thread)
    // Note: On some systems, creating window in main thread is safer.
    // We'll try creating it here since this is the "Display" thread.
    cv::namedWindow("Video Player", cv::WINDOW_AUTOSIZE);

    while (q_process_to_display.pop(frame)) {
        frameCount++;
        
        std::string frameText = "Frame: " + std::to_string(frameCount);
        cv::putText(frame, frameText, cv::Point(10, 30), 
                    cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 2);
        
        auto start = std::chrono::high_resolution_clock::now();
        cv::imshow("Video Player", frame);
        auto end = std::chrono::high_resolution_clock::now();
        totalDisplayTime += std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        
        char key = (char)cv::waitKey(30); // 30ms delay
        if (key == 'q' || key == 27) {
            quit_requested = true;
            // Wake up other threads so they can exit 
            // (Note: queues handle finished flag, but we also set global quit)
             break;
        }
    }
    return NULL;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " <video_path>" << std::endl;
        return -1;
    }

    std::string videoPath = argv[1];
    
    // Open the video file
    cap.open(videoPath);
    
    // Check if video opened successfully
    if (!cap.isOpened()) {
        std::cout << "ERROR: Cannot open video file: " << videoPath << std::endl;
        return -1;
    }
    
    pthread_t t1, t2, t3, t4;

    // Create threads
    pthread_create(&t1, NULL, capture_thread, NULL);
    pthread_create(&t2, NULL, preprocess_thread, NULL);
    pthread_create(&t3, NULL, process_thread, NULL);
    pthread_create(&t4, NULL, display_thread, NULL);

    // Wait for threads to finish
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    pthread_join(t3, NULL);
    pthread_join(t4, NULL);
    
    cap.release();
    std::cout << "\nTotal frames processed: " << frameCount << std::endl;

    if (frameCount > 0) {
        std::cout << "\n--- Profiling Results (Average time per frame) ---" << std::endl;
        std::cout << "Capture Time: " << (totalCaptureTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Preprocess (Resize) Time: " << (totalPreprocessTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Process (Blur) Time: " << (totalProcessTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Draw Bounding Box Time: " << (totalDrawTime / frameCount) / 1000.0 << " ms" << std::endl;
        std::cout << "Display Time: " << (totalDisplayTime / frameCount) / 1000.0 << " ms" << std::endl;
        
        double totalTime = totalCaptureTime + totalPreprocessTime + totalProcessTime + totalDrawTime + totalDisplayTime;
        std::cout << "Total Pipeline Latency: " << (totalTime / frameCount) / 1000.0 << " ms" << std::endl;
    }

    return 0;
}

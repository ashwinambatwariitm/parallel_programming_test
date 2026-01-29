#include <opencv2/opencv.hpp>
#include <iostream>
#include <chrono>
#include <vector>
#include <numeric>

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

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " <video_path>" << std::endl;
        return -1;
    }

    std::string videoPath = argv[1];
    
    // Open the video file
    cv::VideoCapture cap(videoPath);
    
    // Check if video opened successfully
    if (!cap.isOpened()) {
        std::cout << "ERROR: Cannot open video file: " << videoPath << std::endl;
        return -1;
    }

    int frameCount = 0;
    
    std::cout << "Starting video playback... Press 'q' or ESC to quit" << std::endl;
    
    // Create window
    cv::namedWindow("Video Player", cv::WINDOW_AUTOSIZE);

    // Profiling variables
    double totalCaptureTime = 0;
    double totalPreprocessTime = 0;
    double totalProcessTime = 0;
    double totalDrawTime = 0;
    double totalDisplayTime = 0;

    // Basic frame loop
    while (true) {
        cv::Mat frame, preprocessedFrame, processedFrame;
        
        auto start = std::chrono::high_resolution_clock::now();
        // Stage 1: Camera capture / Frame reading
        cap >> frame;
        auto split1 = std::chrono::high_resolution_clock::now();
        
        if (frame.empty()) {
            std::cout << "End of video." << std::endl;
            break;
        }
        
        // Stage 2: Preprocessing (Resize)
        preprocess(frame, preprocessedFrame);
        auto split2 = std::chrono::high_resolution_clock::now();
        
        // Stage 3: Processing (Blur)
        process(preprocessedFrame, processedFrame);
        auto split3 = std::chrono::high_resolution_clock::now();

        // Stage 4: Draw Bounding Boxes
        drawboundingbox(processedFrame);
        auto split4 = std::chrono::high_resolution_clock::now();

        frameCount++;
        
        // Display frame number on the final processed frame
        std::string frameText = "Frame: " + std::to_string(frameCount);
        cv::putText(processedFrame, frameText, cv::Point(10, 30), 
                    cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 2);
        
        // Stage 5: Display
        cv::imshow("Video Player", processedFrame);
        auto split5 = std::chrono::high_resolution_clock::now();
        
        // Accumulate times
        totalCaptureTime += std::chrono::duration_cast<std::chrono::microseconds>(split1 - start).count();
        totalPreprocessTime += std::chrono::duration_cast<std::chrono::microseconds>(split2 - split1).count();
        totalProcessTime += std::chrono::duration_cast<std::chrono::microseconds>(split3 - split2).count();
        totalDrawTime += std::chrono::duration_cast<std::chrono::microseconds>(split4 - split3).count();
        totalDisplayTime += std::chrono::duration_cast<std::chrono::microseconds>(split5 - split4).count();

        // Wait and check for quit key (30ms delay for ~30fps)
        char key = (char)cv::waitKey(30);
        if (key == 'q' || key == 27) {
            break;
        }
    }
    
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

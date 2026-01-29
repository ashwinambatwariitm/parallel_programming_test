#include <opencv2/opencv.hpp>
#include <iostream>

int main(int argc, char** argv) {
    // Check if video path is provided
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " <video_path> [--no-display]" << std::endl;
        std::cout << "Example: " << argv[0] << " /path/to/video.mp4" << std::endl;
        std::cout << "  --no-display : Process frames without displaying (headless mode)" << std::endl;
        return -1;
    }

    std::string videoPath = argv[1];
    bool noDisplay = false;
    
    // Check for no-display flag
    if (argc > 2 && std::string(argv[2]) == "--no-display") {
        noDisplay = true;
        std::cout << "Running in headless mode (no display)" << std::endl;
    }
    
    // Open the video file
    cv::VideoCapture cap(videoPath);
    
    // Check if video opened successfully
    if (!cap.isOpened()) {
        std::cout << "ERROR: Cannot open video file: " << videoPath << std::endl;
        return -1;
    }

    // Get video properties
    int frameWidth = cap.get(cv::CAP_PROP_FRAME_WIDTH);
    int frameHeight = cap.get(cv::CAP_PROP_FRAME_HEIGHT);
    double fps = cap.get(cv::CAP_PROP_FPS);
    int totalFrames = cap.get(cv::CAP_PROP_FRAME_COUNT);
    
    std::cout << "Video Properties:" << std::endl;
    std::cout << "  Resolution: " << frameWidth << "x" << frameHeight << std::endl;
    std::cout << "  FPS: " << fps << std::endl;
    std::cout << "  Total Frames: " << totalFrames << std::endl;
    std::cout << std::endl;
    
    int frameCount = 0;
    int delay = static_cast<int>(1000.0 / fps); // Calculate delay based on FPS
    
    // Create window only if display is enabled
    if (!noDisplay) {
        std::cout << "Attempting to create display window..." << std::endl;
        cv::namedWindow("Video Player", cv::WINDOW_AUTOSIZE);
        std::cout << "Window created. Playing video... (Press 'q' to quit, SPACE to pause)" << std::endl;
    } else {
        std::cout << "Processing frames..." << std::endl;
    }
    
    // Frame loop
    while (true) {
        cv::Mat frame;
        
        // Read the next frame
        cap >> frame;
        
        // Check if frame is empty (end of video)
        if (frame.empty()) {
            std::cout << "\nEnd of video reached." << std::endl;
            break;
        }
        
        frameCount++;
        
        // Print progress every 25 frames
        if (frameCount % 25 == 0 || frameCount == 1) {
            std::cout << "Processing frame " << frameCount << "/" << totalFrames 
                      << " (" << (frameCount * 100 / totalFrames) << "%)\r" << std::flush;
        }
        
        // Process frame (you can add your processing code here)
        // Example: Convert to grayscale, apply filters, detect objects, etc.
        
        if (!noDisplay) {
            // Display frame number overlay
            std::string frameText = "Frame: " + std::to_string(frameCount) + "/" + std::to_string(totalFrames);
            cv::putText(frame, frameText, cv::Point(10, 30), 
                        cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 2);
            
            // Display the frame
            cv::imshow("Video Player", frame);
            
            // Wait for key press (q to quit, space to pause)
            int key = cv::waitKey(delay);
            if (key == 'q' || key == 27) { // 'q' or ESC to quit
                std::cout << "\nStopped by user." << std::endl;
                break;
            } else if (key == ' ') { // Space to pause
                std::cout << "\nPaused at frame " << frameCount << ". Press any key to continue..." << std::endl;
                cv::waitKey(0);
            }
        }
    }
    
    // Release resources
    cap.release();
    if (!noDisplay) {
        cv::destroyAllWindows();
    }
    
    std::cout << "\nTotal frames processed: " << frameCount << std::endl;
    
    return 0;
}

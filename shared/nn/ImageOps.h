// Image primitives on raw interleaved float buffers, for neural network pre- and post-processing.
//
// Pure C++20: no PCL, no OpenCV. The functions reproduce the numeric
// conventions of the OpenCV/NumPy calls used by GraXpert's AI background
// extraction, so that the results can be compared against that reference.
//
// All images are row-major, interleaved (H x W x C), 32-bit float.
#pragma once

#include <cstddef>
#include <vector>

namespace nnops
{

// Bilinear resize with the conventions of cv2.resize( INTER_LINEAR ):
// half-pixel centres, no antialiasing when shrinking, clamped borders.
// dst must hold dstW*dstH*channels samples and must not alias src.
void ResizeBilinear( const float* src, int srcW, int srcH, int channels,
                     float* dst, int dstW, int dstH );

// Pads by repeating the edge pixels: np.pad( mode="edge" ).
// dst must hold (w+2*pad)*(h+2*pad)*channels samples.
void PadEdge( const float* src, int w, int h, int channels, int pad, float* dst );

// Copies the w x h window whose top-left corner is (x0,y0).
void Crop( const float* src, int srcW, int channels, int x0, int y0, int w, int h, float* dst );

// np.median of a float32 array: for an even count, the float32 mean of the
// two central elements. The vector is reordered. Returns 0 for an empty one.
float Median( std::vector<float>& values );

// Median of one channel of an interleaved image.
float ChannelMedian( const float* image, size_t pixels, int channels, int c );

// Median of |x - center| over one channel (median absolute deviation, unscaled).
float ChannelMAD( const float* image, size_t pixels, int channels, int c, float center );

// Kernel size GraXpert passes to cv2.GaussianBlur for a given sigma
// (background_extraction.gaussian_kernel, truncate = 4), followed by OpenCV's
// own rule for a non-positive size. The result is always odd and >= 1;
// 1 means that the blur is a no-op.
int GaussianKernelSize( double sigma );

// Normalized 1-D Gaussian kernel as produced by cv2.getGaussianKernel( n, sigma, CV_32F ).
std::vector<float> GaussianKernel( int n, double sigma );

// In-place separable Gaussian blur equivalent to
// cv2.GaussianBlur( img, (ksize,ksize), sigmaX=sigma, sigmaY=sigma ) on a
// float32 image with the default border (BORDER_REFLECT_101).
void GaussianBlur( float* image, int w, int h, int channels, int ksize, double sigma );

} // namespace nnops

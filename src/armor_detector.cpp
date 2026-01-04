#include "armor_detector.hpp"

void Detector::detect(const Mat &input, string picName) {
  if (is_drawArmor)
    resultPic = input.clone();  // 如果需要绘制盔甲，复制输入图像到 resultPic
  
  Mat binary_img;
  binary_img = preprocessImage(input);  // 对输入图像进行预处理（转换为二值图）

  auto lights_ = findLights(input, binary_img);  // 查找图像中的灯条
  
  auto armors_ = matchLights(lights_, input);  // 根据灯条匹配盔甲

  for (long unsigned int i = 0; i < armors_.size(); i++) {
    armors_[i].number_img = extractNumber(input, armors_[i]);  // 提取盔甲的数字图像
  }

  // 如果需要绘制盔甲，绘制并保存结果图
  if (is_drawArmor) {
    for (long unsigned int i = 0; i < armors_.size(); i++) {
      armors_[i].drawArmor(resultPic);  // 在 resultPic 上绘制盔甲
      imwrite("./result/num_" + picName + "_" + to_string(i) + ".jpg", armors_[i].number_img);  // 保存盔甲数字图像
    }
    imwrite("./result/result_" + picName + "_" + to_string(binary_thres) + ".jpg", resultPic);  // 保存最终结果图
  }
}

Mat Detector::preprocessImage(const Mat &rgb_img) {
  Mat img;
  cvtColor(rgb_img, img, COLOR_RGB2GRAY);  // 将 RGB 图像转换为灰度图像

  Mat binary_img;
  threshold(img, binary_img, binary_thres, 255, THRESH_BINARY);  // 将灰度图像进行二值化处理

  return binary_img;
}

bool Detector::isLight(const Light &light) {
  // 计算灯条的宽高比
  float ratio = light.width / light.length;
  bool ratio_ok = light_params.min_ratio < ratio && ratio < light_params.max_ratio;

  // 判断灯条的倾斜角度是否符合要求
  bool angle_ok = (light.tilt_angle < (light_params.max_angle + 90.0)) && 
                  (light.tilt_angle > (90.0 - light_params.max_angle));

  bool is_light = ratio_ok && angle_ok;  // 如果宽高比和角度符合条件，则认为是灯条

  return is_light;
}

vector<Light> Detector::findLights(const Mat &rgb_img, const Mat &binary_img) {
  vector<vector<cv::Point>> contours;
  vector<cv::Vec4i> hierarchy;
  findContours(binary_img, contours, hierarchy, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);  // 查找二值图像中的轮廓

  vector<Light> lights;

  for (const auto &contour : contours) {
    if (contour.size() < 6) continue;  // 如果轮廓点数小于6，跳过该轮廓

    auto light = Light(contour);  // 创建一个 Light 对象，表示灯条

    if (isLight(light)) {  // 如果符合灯条特征
      int sum_r = 0, sum_b = 0;
      for (const auto &point : contour) {
        sum_r += rgb_img.at<cv::Vec3b>(point.y, point.x)[0];  // 累加红色通道的值
        sum_b += rgb_img.at<cv::Vec3b>(point.y, point.x)[2];  // 累加蓝色通道的值
      }
      // 判断红色和蓝色通道的差值，来确定灯条的颜色
      if (std::abs(sum_r - sum_b) / static_cast<int>(contour.size()) > light_params.color_diff_thresh) {
        light.color = sum_r > sum_b ? EnemyColor::RED : EnemyColor::BLUE;
      }
      // 如果灯条颜色是我们所关注的颜色，则保存该灯条
      if (light.color == ourColor) {
        lights.emplace_back(light);
        light.drawLight(resultPic);  // 在结果图上绘制灯条
      }
    }
  }

  std::sort(lights.begin(), lights.end(), [](const Light &l1, const Light &l2) {
    return l1.center.x < l2.center.x;
  });  // 根据灯条的中心点 x 坐标排序

  return lights;
}

bool Detector::containLight(const int i, const int j, const vector<Light> &lights) {
  const Light &light_1 = lights.at(i), light_2 = lights.at(j);
  auto points = std::vector<cv::Point2f>{light_1.top, light_1.bottom, light_2.top, light_2.bottom};
  auto bounding_rect = cv::boundingRect(points);  // 计算包围框
  double avg_length = (light_1.length + light_2.length) / 2.0;
  double avg_width = (light_1.width + light_2.width) / 2.0;

  // 判断是否有其他灯条在这两个灯条之间
  for (int k = i + 1; k < j; k++) {
    const Light &test_light = lights.at(k);

    if (test_light.width > 2 * avg_width || test_light.length < 0.5 * avg_length) {
      continue;  // 防止噪声干扰（例如数字、红点准星等）
    }

    if (bounding_rect.contains(test_light.top) || bounding_rect.contains(test_light.bottom) ||
        bounding_rect.contains(test_light.center)) {
      return true;  // 如果有灯条在这两个灯条之间，返回 true
    }
  }
  return false;  // 否则返回 false
}

ArmorType Detector::isArmor(const Light &light_1, const Light &light_2) {
  // 判断两个灯条是否符合盔甲的特征（包括灯条的长度比、中心距离、倾斜角度等）
  float light_length_ratio = light_1.length < light_2.length ? light_1.length / light_2.length : light_2.length / light_1.length;
  bool light_ratio_ok = light_length_ratio > armor_params.min_light_ratio;

  // 计算两个灯条中心点的距离
  float avg_light_length = (light_1.length + light_2.length) / 2;
  float center_distance = cv::norm(light_1.center - light_2.center) / avg_light_length;
  bool center_distance_ok = (armor_params.min_small_center_distance <= center_distance &&
                             center_distance < armor_params.max_small_center_distance) ||
                            (armor_params.min_large_center_distance <= center_distance &&
                             center_distance < armor_params.max_large_center_distance);

  // 判断灯条之间的角度是否符合
  cv::Point2f diff = light_1.center - light_2.center;
  float angle = std::abs(std::atan(diff.y / diff.x)) / CV_PI * 180;
  float angle_difference = std::abs(light_1.tilt_angle - light_2.tilt_angle);
  bool angle_ok = angle < armor_params.max_angle && angle_difference < armor_params.max_angle_difference;

  bool is_armor = light_ratio_ok && center_distance_ok && angle_ok;  // 如果符合条件，则为有效盔甲

  ArmorType type;
  if (is_armor) {
    type = center_distance > armor_params.min_large_center_distance ? ArmorType::LARGE : ArmorType::SMALL;
  } else {
    type = ArmorType::INVALID;
  }

  return type;  // 返回盔甲类型（大、小或无效）
}

std::vector<Armor> Detector::matchLights(const std::vector<Light> &lights, const Mat &img) {
  std::vector<Armor> armors;
  // 遍历所有灯条对，尝试配对成盔甲
  for (auto light_1 = lights.begin(); light_1 != lights.end(); light_1++) {
    double max_iter_width = light_1->length * armor_params.max_large_center_distance;
    double min_iter_width = light_1->width;

    for (auto light_2 = light_1 + 1; light_2 != lights.end(); light_2++) {
      double distance_1_2 = light_2->center.x - light_1->center.x;
      if (distance_1_2 < min_iter_width) continue;
      if (distance_1_2 > max_iter_width) break;

      if (containLight(light_1 - lights.begin(), light_2 - lights.begin(), lights)) {
        continue;  // 如果灯条之间有其他灯条，跳过该配对
      }

      auto type = isArmor(*light_1, *light_2);  // 判断是否为盔甲
      if (type != ArmorType::INVALID) {
        auto armor = Armor(*light_1, *light_2);  // 创建盔甲对象
        armor.type = type;
        armors.emplace_back(armor);  // 将有效盔甲添加到结果中
      }
    }
  }
  return armors;
}


Mat Detector::extractNumber(const Mat &src, Armor &armor){
  // Light length in image
  static const int light_length = 12;
  // Image size after warp
  static const int warp_height = 28;
  static const int small_armor_width = 32;
  static const int large_armor_width = 54;
  // Number ROI size
  static const Size roi_size(20, 28);
  static const Size input_size(28*10, 28*10);

  // Warp perspective transform
  // Point2f lights_vertices_p[4] = {
  //   armor.left_light.bottom, armor.left_light.top, armor.right_light.top, armor.right_light.bottom};

  armor.lights_vertices[0] = armor.left_light.bottom;
  armor.lights_vertices[1] = armor.left_light.top;
  armor.lights_vertices[2] = armor.right_light.top;
  armor.lights_vertices[3] = armor.right_light.bottom;


  const int top_light_y = (warp_height - light_length) / 2 - 1;
  const int bottom_light_y = top_light_y + light_length;
  const int warp_width = armor.type == ArmorType::SMALL ? small_armor_width : large_armor_width;
  Point2f target_vertices[4] = {
    Point(0, bottom_light_y),
    Point(0, top_light_y),
    Point(warp_width - 1, top_light_y),
    Point(warp_width - 1, bottom_light_y),
  };
  Mat number_image;
  auto rotation_matrix = getPerspectiveTransform(armor.lights_vertices, target_vertices);
  warpPerspective(src, number_image, rotation_matrix, Size(warp_width, warp_height));

  // Get ROI
  number_image = number_image(Rect(Point((warp_width - roi_size.width) / 2, 0), roi_size));

  // Binarize
  cvtColor(number_image, number_image, COLOR_RGB2GRAY);
  threshold(number_image, number_image, 0, 255, THRESH_BINARY | THRESH_OTSU);
  resize(number_image, number_image, input_size);
  return number_image;
}
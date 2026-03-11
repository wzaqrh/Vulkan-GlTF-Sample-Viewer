/*
* View frustum culling class
*
* Copyright (C) 2016 by Sascha Willems - www.saschawillems.de
*
* This code is licensed under the MIT license (MIT) (http://opensource.org/licenses/MIT)
*/
#pragma once

#include <array>
#include <cmath>
#include <vector>
#include <glm/glm.hpp>

namespace vks
{
	class Frustum
	{
	public:
		enum side { LEFT = 0, RIGHT = 1, TOP = 2, BOTTOM = 3, BACK = 4, FRONT = 5 };
		std::array<glm::vec4, 6> planes;

		Frustum() {}
		explicit Frustum(glm::mat4 matrix) {
			update(matrix);
		}

		bool containsPoint(glm::vec3 pos, float epsilon = 1e-5f) const
		{
			for (size_t i = 0; i < planes.size(); ++i)
			{
				if ((planes[i].x * pos.x) + (planes[i].y * pos.y) + (planes[i].z * pos.z) + planes[i].w < -epsilon) return false;
			}
			return true;
		}

		void update(glm::mat4 matrix)
		{
			planes[LEFT].x = matrix[0].w + matrix[0].x;
			planes[LEFT].y = matrix[1].w + matrix[1].x;
			planes[LEFT].z = matrix[2].w + matrix[2].x;
			planes[LEFT].w = matrix[3].w + matrix[3].x;

			planes[RIGHT].x = matrix[0].w - matrix[0].x;
			planes[RIGHT].y = matrix[1].w - matrix[1].x;
			planes[RIGHT].z = matrix[2].w - matrix[2].x;
			planes[RIGHT].w = matrix[3].w - matrix[3].x;

			planes[TOP].x = matrix[0].w - matrix[0].y;
			planes[TOP].y = matrix[1].w - matrix[1].y;
			planes[TOP].z = matrix[2].w - matrix[2].y;
			planes[TOP].w = matrix[3].w - matrix[3].y;

			planes[BOTTOM].x = matrix[0].w + matrix[0].y;
			planes[BOTTOM].y = matrix[1].w + matrix[1].y;
			planes[BOTTOM].z = matrix[2].w + matrix[2].y;
			planes[BOTTOM].w = matrix[3].w + matrix[3].y;

		#if GLM_DEPTH_CLIP_SPACE == GLM_DEPTH_ZERO_TO_ONE
			planes[BACK].x = matrix[0].z;
			planes[BACK].y = matrix[1].z;
			planes[BACK].z = matrix[2].z;
			planes[BACK].w = matrix[3].z;
		#else
			planes[BACK].x = matrix[0].w + matrix[0].z;
			planes[BACK].y = matrix[1].w + matrix[1].z;
			planes[BACK].z = matrix[2].w + matrix[2].z;
			planes[BACK].w = matrix[3].w + matrix[3].z;
		#endif

			planes[FRONT].x = matrix[0].w - matrix[0].z;
			planes[FRONT].y = matrix[1].w - matrix[1].z;
			planes[FRONT].z = matrix[2].w - matrix[2].z;
			planes[FRONT].w = matrix[3].w - matrix[3].z;

			for (size_t i = 0; i < planes.size(); ++i)
			{
				float length = std::sqrt(planes[i].x * planes[i].x + planes[i].y * planes[i].y + planes[i].z * planes[i].z);
				if (length <= 1e-6f) continue;
				planes[i] /= length;
			}
		}
		
		bool checkSphere(glm::vec3 pos, float radius) const
		{
			for (size_t i = 0; i < planes.size(); ++i)
			{
				if ((planes[i].x * pos.x) + (planes[i].y * pos.y) + (planes[i].z * pos.z) + planes[i].w <= -radius)
				{
					return false;
				}
			}
			return true;
		}

		bool checkAABB(glm::vec3 min, glm::vec3 max) const
		{
		#if 1
			const glm::vec3 corners[8] = {
				{min.x, min.y, min.z},
				{max.x, min.y, min.z},
				{min.x, max.y, min.z},
				{max.x, max.y, min.z},
				{min.x, min.y, max.z},
				{max.x, min.y, max.z},
				{min.x, max.y, max.z},
				{max.x, max.y, max.z}
			};
			for (size_t i = 0; i < planes.size(); ++i) {
				bool insideCount = false;
				for (int j = 0; j < 8 && !insideCount; ++j) {
					float d = planes[i].x * corners[j].x +
							planes[i].y * corners[j].y +
							planes[i].z * corners[j].z +
							planes[i].w;
					if (d > 0.0f) insideCount = true;
				}
				if (!insideCount) return false;
			}
			return true;
		#else
			for (size_t i = 0; i < planes.size(); ++i)
			{
				const glm::vec3 p(
					planes[i].x >= 0.0f ? max.x : min.x,
					planes[i].y >= 0.0f ? max.y : min.y,
					planes[i].z >= 0.0f ? max.z : min.z);
				if ((planes[i].x * p.x) + (planes[i].y * p.y) + (planes[i].z * p.z) + planes[i].w < 0.0f) return false;
			}
			return true;
		#endif
		}

		bool getCorners(std::array<glm::vec3, 8>& outCorners, float epsilon = 1e-6f) const
		{
			const bool ok0 = intersectPlaneTriplet(planes[LEFT], planes[TOP], planes[BACK], outCorners[0], epsilon);
			const bool ok1 = intersectPlaneTriplet(planes[RIGHT], planes[TOP], planes[BACK], outCorners[1], epsilon);
			const bool ok2 = intersectPlaneTriplet(planes[LEFT], planes[BOTTOM], planes[BACK], outCorners[2], epsilon);
			const bool ok3 = intersectPlaneTriplet(planes[RIGHT], planes[BOTTOM], planes[BACK], outCorners[3], epsilon);
			const bool ok4 = intersectPlaneTriplet(planes[LEFT], planes[TOP], planes[FRONT], outCorners[4], epsilon);
			const bool ok5 = intersectPlaneTriplet(planes[RIGHT], planes[TOP], planes[FRONT], outCorners[5], epsilon);
			const bool ok6 = intersectPlaneTriplet(planes[LEFT], planes[BOTTOM], planes[FRONT], outCorners[6], epsilon);
			const bool ok7 = intersectPlaneTriplet(planes[RIGHT], planes[BOTTOM], planes[FRONT], outCorners[7], epsilon);
			return ok0 && ok1 && ok2 && ok3 && ok4 && ok5 && ok6 && ok7;
		}

		bool clipAABB(glm::vec3 min, glm::vec3 max, std::vector<glm::vec3>& outPoints, float epsilon = 1e-5f) const
		{
			outPoints.clear();
			if (!checkAABB(min, max)) return false;

			outPoints.reserve(64);
			const std::array<glm::vec3, 8> boxCorners = {
				glm::vec3(min.x, min.y, min.z),
				glm::vec3(max.x, min.y, min.z),
				glm::vec3(min.x, max.y, min.z),
				glm::vec3(max.x, max.y, min.z),
				glm::vec3(min.x, min.y, max.z),
				glm::vec3(max.x, min.y, max.z),
				glm::vec3(min.x, max.y, max.z),
				glm::vec3(max.x, max.y, max.z),
			};

			for (const auto& corner : boxCorners)
			{
				if (containsPoint(corner, epsilon)) appendUniquePoint(outPoints, corner, epsilon);
			}

			std::array<glm::vec3, 8> frustumCorners{};
			const bool hasFrustumCorners = getCorners(frustumCorners, epsilon);
			if (hasFrustumCorners)
			{
				for (const auto& corner : frustumCorners)
				{
					if (pointInsideAABB(corner, min, max, epsilon)) appendUniquePoint(outPoints, corner, epsilon);
				}
			}

			static constexpr std::array<std::array<size_t, 2>, 12> kBoxEdges = {
				std::array<size_t, 2>{ 0, 1 }, std::array<size_t, 2>{ 1, 3 }, std::array<size_t, 2>{ 3, 2 }, std::array<size_t, 2>{ 2, 0 },
				std::array<size_t, 2>{ 4, 5 }, std::array<size_t, 2>{ 5, 7 }, std::array<size_t, 2>{ 7, 6 }, std::array<size_t, 2>{ 6, 4 },
				std::array<size_t, 2>{ 0, 4 }, std::array<size_t, 2>{ 1, 5 }, std::array<size_t, 2>{ 2, 6 }, std::array<size_t, 2>{ 3, 7 },
			};
			for (const auto& edge : kBoxEdges)
			{
				const glm::vec3 p0 = boxCorners[edge[0]];
				const glm::vec3 p1 = boxCorners[edge[1]];
				for (size_t i = 0; i < planes.size(); ++i)
				{
					glm::vec3 intersectionPoint{};
					if (!intersectSegmentPlane(p0, p1, planes[i], intersectionPoint, epsilon)) continue;
					if (!pointInsideAABB(intersectionPoint, min, max, epsilon)) continue;
					if (!containsPoint(intersectionPoint, epsilon)) continue;
					appendUniquePoint(outPoints, intersectionPoint, epsilon);
				}
			}

			if (hasFrustumCorners)
			{
				const std::array<glm::vec4, 6> boxPlanes = {
					glm::vec4(1.0f, 0.0f, 0.0f, -min.x),
					glm::vec4(-1.0f, 0.0f, 0.0f, max.x),
					glm::vec4(0.0f, 1.0f, 0.0f, -min.y),
					glm::vec4(0.0f, -1.0f, 0.0f, max.y),
					glm::vec4(0.0f, 0.0f, 1.0f, -min.z),
					glm::vec4(0.0f, 0.0f, -1.0f, max.z),
				};
				static constexpr std::array<std::array<size_t, 2>, 12> kFrustumEdges = {
					std::array<size_t, 2>{ 0, 1 }, std::array<size_t, 2>{ 1, 3 }, std::array<size_t, 2>{ 3, 2 }, std::array<size_t, 2>{ 2, 0 },
					std::array<size_t, 2>{ 4, 5 }, std::array<size_t, 2>{ 5, 7 }, std::array<size_t, 2>{ 7, 6 }, std::array<size_t, 2>{ 6, 4 },
					std::array<size_t, 2>{ 0, 4 }, std::array<size_t, 2>{ 1, 5 }, std::array<size_t, 2>{ 2, 6 }, std::array<size_t, 2>{ 3, 7 },
				};
				for (const auto& edge : kFrustumEdges)
				{
					const glm::vec3 p0 = frustumCorners[edge[0]];
					const glm::vec3 p1 = frustumCorners[edge[1]];
					for (const auto& boxPlane : boxPlanes)
					{
						glm::vec3 intersectionPoint{};
						if (!intersectSegmentPlane(p0, p1, boxPlane, intersectionPoint, epsilon)) continue;
						if (!pointInsideAABB(intersectionPoint, min, max, epsilon)) continue;
						if (!containsPoint(intersectionPoint, epsilon)) continue;
						appendUniquePoint(outPoints, intersectionPoint, epsilon);
					}
				}
			}

			return !outPoints.empty();
		}

	private:
		static bool pointInsideAABB(const glm::vec3& point, const glm::vec3& min, const glm::vec3& max, float epsilon)
		{
			if (point.x < min.x - epsilon || point.x > max.x + epsilon) return false;
			if (point.y < min.y - epsilon || point.y > max.y + epsilon) return false;
			if (point.z < min.z - epsilon || point.z > max.z + epsilon) return false;
			return true;
		}

		static void appendUniquePoint(std::vector<glm::vec3>& points, const glm::vec3& point, float epsilon)
		{
			const float epsilon2 = epsilon * epsilon;
			for (const auto& p : points)
			{
				const glm::vec3 d = p - point;
				if (glm::dot(d, d) <= epsilon2) return;
			}
			points.push_back(point);
		}

		static bool intersectSegmentPlane(const glm::vec3& p0, const glm::vec3& p1, const glm::vec4& plane, glm::vec3& outPoint, float epsilon)
		{
			const glm::vec3 n(plane.x, plane.y, plane.z);
			const float d0 = glm::dot(n, p0) + plane.w;
			const float d1 = glm::dot(n, p1) + plane.w;
			if ((d0 > epsilon && d1 > epsilon) || (d0 < -epsilon && d1 < -epsilon)) return false;
			const float denom = d0 - d1;
			if (std::abs(denom) <= epsilon) return false;

			float t = d0 / denom;
			if (t < -epsilon || t > 1.0f + epsilon) return false;
			t = glm::clamp(t, 0.0f, 1.0f);
			outPoint = p0 + (p1 - p0) * t;
			return true;
		}

		static bool intersectPlaneTriplet(const glm::vec4& p0, const glm::vec4& p1, const glm::vec4& p2, glm::vec3& outPoint, float epsilon)
		{
			const glm::vec3 n0(p0.x, p0.y, p0.z);
			const glm::vec3 n1(p1.x, p1.y, p1.z);
			const glm::vec3 n2(p2.x, p2.y, p2.z);

			const glm::vec3 n1xn2 = glm::cross(n1, n2);
			const float denom = glm::dot(n0, n1xn2);
			if (std::abs(denom) <= epsilon) return false;

			outPoint = (-p0.w * n1xn2 - p1.w * glm::cross(n2, n0) - p2.w * glm::cross(n0, n1)) / denom;
			return true;
		}
	};
}

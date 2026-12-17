/**
* \class CAmbisonicSoundFieldRotator
*
* \brief Declaration of CAmbisonicSoundFieldRotator class
* \date	November 2026
*
* \authors 3DI-DIANA Research Group (University of Malaga), in alphabetical order: M. Cuevas-Rodriguez, D. Gonzalez-Toledo, R. Liceras-Ramírez, L. Molina-Tanco ||
* Coordinated by , A. Reyes-Lecuona (University of Malaga)||
* \b Contact: areyes@uma.es
*
* \b Copyright: University of Malaga
* 
* \b Contributions: (additional authors/contributors can be added here)
*
* \b Project: SONICOM ||
* \b Website: https://www.sonicom.eu/
*
* \b Acknowledgement: This project has received funding from the European Union�s Horizon 2020 research and innovation programme under grant agreement no.101017743
* 
* \b Licence: This program is free software, you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.
*/

#ifndef _CAMBISONIC_SOUNDFIELD_ROTATOR_HPP_
#define _CAMBISONIC_SOUNDFIELD_ROTATOR_HPP_


#include <string>
#include <vector>
#include <cmath>
#include <mutex>

#include <Common/Buffer.hpp>
#include <Common/Matrix.hpp>
#include <Common/Quaternion.hpp>


namespace BRTProcessing {	
	/**
		* @brief Calculate the rotation matrices for ambisonic sound field rotation based on a given quaternion.
		* 
		* This class and its methods are based on the work of Joseph Ivanic and Klaus Ruedenberg. 
		* Rotation Matrices for Real Spherical Harmonics. Direct Determination by Recursion
		* https://doi.org/10.1021/jp953350u and its corrections 
		* https://pubs.acs.org/jpcafh/article-pdf/102/45/9099/521572/jp9833350.pdf&ved=2ahUKEwjpuvLV8P-XAxWd_rsIHWfgPNAQFnoECB8QAQ&usg=AOvVaw3AunoXLkZU2M0y22BmdC87.
		*/
	class CAmbisonicSoundFieldRotator {
	public:
			
		CAmbisonicSoundFieldRotator(): 
			initialized { false }
			,ambisonicOrder { 0 }
			,mapR1toMath { 1, 2, 0 }			
			{			
		}

		/**
		 * @brief Calculate the rotation matrices for ambisonic sound field rotation based on a given quaternion and ambisonic order.
		 * @param _quaternion 
		 * @param _ambisonicOrder 
		 */
		void UpdateRotationMatrices(const Common::CTransform & _soundFieldTransform, int _ambisonicOrder) {
			std::lock_guard<std::mutex> lock(mutex);

			Common::CQuaternion & _soundFieldOrientation = _soundFieldTransform.GetOrientation();

			rotationMatrices.clear();

			Common::CMatrix<float> R1 = XYZtoYZX(_soundFieldOrientation.RotateMatrix());
			ambisonicOrder = _ambisonicOrder;
			CalculateRMatrix(_ambisonicOrder, R1);
			initialized = true;
		}

		Common::CMatrix<float> GetRotationMatrix(size_t l) {			
			return GetRotationMatrixInternal(l);
		}

		void ClearRotationMatrices() {
			std::lock_guard<std::mutex> lock(mutex);
			rotationMatrices.clear();
			initialized = false;
		}


		bool Process(const std::vector<CMonoBuffer<float>> & inBuffer, std::vector<CMonoBuffer<float>> & outBuffer) {
			std::lock_guard<std::mutex> lock(mutex);
			
			if (!initialized) {
				SET_RESULT(RESULT_ERROR_NOTINITIALIZED, "Rotation matrices not initialized");
				return false;
			}			

			outBuffer = std::vector<CMonoBuffer<float>>(inBuffer.size(), CMonoBuffer<float>(inBuffer.at(0).size(), 0.0f));

			//if (!soundFieldArray.empty()) {
			outBuffer.at(0) = inBuffer.at(0);
			//}

			if (inBuffer.size() > 1) {
				RotateSoundFieldRecursive(1, inBuffer, outBuffer, 1);
			}

			//soundFieldArray = buffer;
			//ambisonicRotationMatrices.ClearRotationMatrices();
			return true;
		}

	private:

		/// Methods
		Common::CMatrix<float> GetRotationMatrixInternal(size_t l) {			
			if (l > rotationMatrices.size()) {
				SET_RESULT(RESULT_ERROR_OUTOFRANGE, "Requested rotation matrix order is out of range");
				return Common::CMatrix<float>(0, 0);
			}
			return rotationMatrices.at(l);
		}
		

		void RotateSoundFieldRecursive(int l, const std::vector<CMonoBuffer<float>> & source, std::vector<CMonoBuffer<float>> & dest, int offset) {
			if (l > ambisonicOrder) return;

			const Common::CMatrix<float> & R_l = GetRotationMatrixInternal(l - 1);
			int dim = 2 * l + 1;

			for (int i = 0; i < dim; i++) {
				for (int j = 0; j < dim; j++) {
					for (int k = 0; k < dest[i + offset].size(); k++) {
						//dest[i + offset][k] += R_l(i, j) * source[j + offset][k];
						dest.at(static_cast<size_t>(i) + offset).at(k) += R_l(i, j) * source.at(static_cast<size_t>(j) + offset).at(k);
					}
				}
			}
			RotateSoundFieldRecursive(l + 1, source, dest, offset + dim);
		}



		///
		/**
			* @brief Change coordinate system from XYZ to YZX for the rotation matrix
			* @param R1 
			* @return 
			*/
		Common::CMatrix<float> XYZtoYZX(const Common::CMatrix<float> & R1) {
				
			if (R1.numRows() != 3 || R1.numCols() != 3) {
				SET_RESULT(RESULT_ERROR_INVALID_PARAM, "Input matrix must be 3x3");
				return Common::CMatrix<float>(3, 3);
			}

			Common::CMatrix<float> R1_mapped(3, 3);
			for (int i = 0; i < 3; i++) {
				for (int j = 0; j < 3; j++) {
					R1_mapped(i, j) = R1(mapR1toMath[i], mapR1toMath[j]);
				}
			}
			return R1_mapped;
		}

		Common::CMatrix<float> CalculateRMatrix(int l, const Common::CMatrix<float> & R_1) {

			if (l == 1) {
				if (rotationMatrices.empty())
					rotationMatrices.push_back(R_1);
				return R_1;
			}

			Common::CMatrix<float> R_prev = CalculateRMatrix(l - 1, R_1);

			int dim = 2 * l + 1;
			Common::CMatrix<float> R_l(dim, dim);
			std::vector<int> range = range_l(l);

			for (int i = 0; i < dim; ++i) {
				for (int j = 0; j < dim; ++j) {
					R_l(i, j) = Rmm(l, range[i], range[j], R_1);
				}
			}

			rotationMatrices.push_back(R_l);
			return R_l;
		}

		std::vector<int> range_l(int l) {
			std::vector<int> v;
			for (int i = -l; i <= l; ++i)
				v.push_back(i);
			return v;
		}

		inline int delta(float i, float j) {
			return (i == j) ? 1 : 0;
		}

		double Rmm(float l, float m, float mp, Common::CMatrix<float> R_1) {
			if (l == 1) {
				return R_1(m + 1, mp + 1);
			}

			float u = umm(l, m, mp);
			float v = vmm(l, m, mp);
			float w = wmm(l, m, mp);

			float result = 0.0;
			constexpr float EPS = 1e-9;

			if (std::abs(u) > EPS) {
				result += u * Umm(l, m, mp, R_1);
			}

			if (std::abs(v) > EPS) {
				result += v * Vmm(l, m, mp, R_1);
			}

			if (std::abs(w) > EPS) {
				result += w * Wmm(l, m, mp, R_1);
			}

			return result;
		}

		float umm(float l, float m, float mp) {
			float umm = 0.0f;

			if (abs(mp) < l) {
				umm = sqrt(((l + m) * (l - m)) / ((l + mp) * (l - mp)));
			} else if (abs(mp) == l) {
				umm = sqrt(((l + m) * (l - m)) / ((2 * l) * (2 * l - 1)));
			} else {
				umm = 0.0f;
			}

			return umm;
		}

		float Umm(float l, float m, float mp, Common::CMatrix<float> R_1) {
			float Umm = 0.0f;

			if (m == 0) {
				return P(0, l, 0, mp, R_1);
			} else if (m > 0) {
				return P(0, l, m, mp, R_1);
			} else if (m < 0) {
				return P(0, l, m, mp, R_1);
			}

			return Umm;
		}

		float vmm(float l, float m, float mp) {
			float vmm = 0.0f;

			if (abs(mp) < l) {
				vmm = 0.5 * sqrt(((1 + delta(m, 0)) * (l + abs(m) - 1) * (l + abs(m))) / ((l + mp) * (l - mp))) * (1 - 2 * delta(m, 0));
			} else if (abs(mp) == l) {
				vmm = 0.5 * sqrt(((1 + delta(m, 0)) * (l + abs(m) - 1) * (l + abs(m))) / ((2 * l) * (2 * l - 1))) * (1 - 2 * delta(m, 0));
			} else {
				vmm = 0.0f;
			}

			return vmm;
		}

		float Vmm(float l, float m, float mp, Common::CMatrix<float> R_1) {
			float Vmm = 0.0f;

			if (m == 0) {
				return P(1, l, 1, mp, R_1) + P(-1, l, -1, mp, R_1);
			} else if (m > 0) {
				return P(1, l, m - 1, mp, R_1) * sqrt(1 + delta(m, 1)) - P(-1, l, -m + 1, mp, R_1) * (1 - delta(m, 1));
			} else if (m < 0) {
				return P(1, l, m + 1, mp, R_1) * (1 - delta(m, -1)) + P(-1, l, -m - 1, mp, R_1) * sqrt(1 + delta(m, -1));
			}

			return Vmm;
		}

		float wmm(float l, float m, float mp) {
			float wmm = 0.0f;

			if (abs(mp) < l) {
				wmm = -0.5 * sqrt(((l - abs(m) - 1) * (l - abs(m))) / ((l + mp) * (l - mp))) * (1 - delta(m, 0));
			} else if (abs(mp) == l) {
				wmm = -0.5 * sqrt(((l - abs(m) - 1) * (l - abs(m))) / ((2 * l) * (2 * l - 1))) * (1 - delta(m, 0));
			} else {
				wmm = 0.0f;
			}

			return wmm;
		}

		float Wmm(float l, float m, float mp, Common::CMatrix<float> R_1) {
			float Wmm = 0.0f;

			if (m == 0) {
				return 0.0;
			} else if (m > 0) {
				return P(1, l, m + 1, mp, R_1) + P(-1, l, -m - 1, mp, R_1);
			} else if (m < 0) {
				return P(1, l, m - 1, mp, R_1) - P(-1, l, -m + 1, mp, R_1);
			}

			return Wmm;
		}

		float P(int i, int l, int mu, int mp, const Common::CMatrix<float> & R_1) {
			const Common::CMatrix<float> & R_prev = rotationMatrices[l - 2];

			auto idx = [&](int m) { return m + (l - 1); };

			if (abs(mp) < l) {
				return R_1(i + 1, 1) * R_prev(idx(mu), idx(mp));

			} else if (mp == l) {
				return R_1(i + 1, 2) * R_prev(idx(mu), idx(l - 1)) - R_1(i + 1, 0) * R_prev(idx(mu), idx(-(l - 1)));

			} else if (mp == -l) {
				return R_1(i + 1, 2) * R_prev(idx(mu), idx(-(l - 1))) + R_1(i + 1, 0) * R_prev(idx(mu), idx(l - 1));

			} else {
				return 0.0f;
			}
		}


		//////////////////
		/// Attributes
		/////////////////
		mutable std::mutex mutex; // To avoid access collisions			
		int ambisonicOrder;
		bool initialized;

		std::vector<Common::CMatrix<float>> rotationMatrices;
			

		//int mapR1toMath[3] = { 1, 2, 0 }; 
		int mapR1toMath[3]; 
	};

	
}
#endif
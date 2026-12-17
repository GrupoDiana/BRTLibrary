#ifndef _CMATRIX_HPP_
#define _CMATRIX_HPP_

#include <iostream>
#include <vector>

namespace Common {

	template <typename TypeD> 
	class CMatrix {

	public:
		CMatrix()
			: rows(0)
			, cols(0)
			, data() { }

		CMatrix(size_t _rows, size_t _cols, TypeD _initValue = TypeD())
			: rows(_rows)
			, cols(_cols)
			, data(_rows, std::vector<TypeD>(_cols, _initValue)) { }

		CMatrix(const std::vector<std::vector<TypeD>> & values)
			: rows(values.size())
			, cols(values[0].size())
			, data(values) { }

		CMatrix(std::initializer_list<std::initializer_list<TypeD>> initList) {
			rows = initList.size();
			cols = initList.begin()->size();
			data.assign(rows, std::vector<TypeD>(cols));
			size_t i = 0;
			for (const auto & row : initList) {
				size_t j = 0;
				for (const auto & val : row) {
					data[i][j++] = val;
				}
				++i;
			}
		}

		/**
		 * @brief Matrix transpose function
		 * @return 
		 */
		CMatrix<TypeD> Transpose() const {
			CMatrix<TypeD> transposed(cols, rows, TypeD());

			for (size_t i = 0; i < rows; ++i) {
				for (size_t j = 0; j < cols; ++j) {
					transposed(j, i) = data[i][j];
				}
			}

			return transposed;
		}

		/**
		 * @brief Flip the rows of a 3x3 matrix in place
		 */
		void FlipRows3() {
			if (rows < 3) return;
			std::swap(data[0], data[2]);
			std::swap(data[1], data[0]);
			std::swap(data[2], data[1]);
		}

		/**
		 * @brief CMatrix assignment operator using initializer list
		 * @param initList 
		 * @return 
		 */
		CMatrix & operator=(std::initializer_list<std::initializer_list<TypeD>> initList) {
			size_t i = 0;
			for (const auto & row : initList) {
				size_t j = 0;
				for (const auto & val : row)
					data[i][j++] = val;
				++i;
			}
			return *this;
		}

		/**
		 * @brief Overloaded operator() to access matrix elements
		 * @param i 
		 * @param j 
		 * @return 
		 */
		TypeD & operator()(size_t i, size_t j) { 
			return data[i][j]; 
		}
		
		/**
		 * @brief Overloaded operator() to access matrix elements (const version)
		 * @param i 
		 * @param j 
		 * @return 
		 */
		const TypeD & operator()(size_t i, size_t j) const { 
			return data[i][j]; 
		}

		size_t numRows() const { return rows; }
		size_t numCols() const { return cols; }

		CMatrix<TypeD> operator+(const CMatrix<TypeD> & other) const {
			CMatrix<TypeD> result(rows, cols);
			for (size_t i = 0; i < rows; ++i)
				for (size_t j = 0; j < cols; ++j)
					result(i, j) = data[i][j] + other(i, j);
			return result;
		}

		CMatrix<TypeD> operator*(const CMatrix<TypeD> & other) const {
			CMatrix<TypeD> result(rows, other.cols, TypeD());
			for (size_t i = 0; i < rows; ++i)
				for (size_t j = 0; j < other.cols; ++j)
					for (size_t k = 0; k < cols; ++k)
						result(i, j) += data[i][k] * other(k, j);
			return result;
		}

		Common::CVector3 operator*(const Common::CVector3 & v) const {
			if (rows != 3 || cols != 3) {
				return Common::CVector3(0.0, 0.0, 0.0);
			}

			return Common::CVector3(
				data[0][0] * v.x + data[0][1] * v.y + data[0][2] * v.z,
				data[1][0] * v.x + data[1][1] * v.y + data[1][2] * v.z,
				data[2][0] * v.x + data[2][1] * v.y + data[2][2] * v.z);
		}

	private:
		///////////////
		/// Attibutes
		///////////////
		std::vector<std::vector<TypeD>> data;
		size_t rows;
		size_t cols;
	};
}
#endif
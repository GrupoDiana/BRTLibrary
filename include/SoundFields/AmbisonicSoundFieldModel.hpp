/**
* \class CAmbisonicSoundFieldModel
*
* \brief Declaration of CAmbisonicSoundFieldModel class
* \date	November 2026
*
* \authors 3DI-DIANA Research Group (University of Malaga), in alphabetical order: M. Cuevas-Rodriguez, D. Gonzalez-Toledo, L. Molina-Tanco ||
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

#ifndef _SOUND_FIELD_AMBISONIC_MODEL_HPP
#define _SOUND_FIELD_AMBISONIC_MODEL_HPP

#include <vector>
#include <SoundFields/SoundFieldModelBase.hpp>
#include <ProcessingModules/AmbisonicSoundFieldRotator.hpp>


namespace BRTSoundFields {
class CAmbisonicSoundFieldModel : public CSoundFieldModelBase {

	public:			
		CAmbisonicSoundFieldModel(const std::string& _sourceID, int _ambisonicOrder)
			: CSoundFieldModelBase(_sourceID, TSoundFieldType::Native)			
			{
			ambisonicOrder = _ambisonicOrder;
			//CSoundFieldModelBase::SetAmbisonicOrder(_ambisonicOrder);
		}

		/**
		 * @brief Set the data for a specific ambisonic channel. The channel index must be within the range of the current ambisonic order.
		 * @param channel 
		 * @param data 
		 * @return 
		 */
		bool SetAmbisonicChannel(int channel, const CMonoBuffer<float> & data) {
			return CSoundFieldModelBase::SetAmbisonicChannel(channel, data);
		}

	private:		


		void UpdateSoundFieldTransform(const Common::CTransform & _soundFieldTransform) override {
			//std::lock_guard<std::mutex> l(processMutex);
			ambisonicSoundFiledRotator.UpdateRotationMatrices(_soundFieldTransform, ambisonicOrder);			
		}

		/**
		 * @brief Actions when the entry points are ready
		 * @param _entryPointID 
		 */
		void ProcessInputSamples() override {
			std::lock_guard<std::mutex> l(processMutex);			
			
			/*CMonoBuffer<float> outBuffer;
			CMonoBuffer<float> inBuffer = GetInputBufferWithGain();
			SetOutputBuffer(inBuffer);
			PropagateBuffer();	*/

			///			 
			std::vector<CMonoBuffer<float>> outBuffer;
			std::vector<CMonoBuffer<float>> inBuffer = GetInputBufferWithGain();

			Common::CTransform soundFieldPosition = GetSoundFieldTransform();			
			if (inBuffer.size() != 0) {				
				// Rotate				
				ambisonicSoundFiledRotator.Process(inBuffer, outBuffer);
				//outBuffer = inBuffer; //temporary, just to propagate the buffer
				//
				SetOutputBuffer(outBuffer);
				PropagateBuffer();
			}
			///
		}

		/**
		* @brief Implementation of the virtual method for processing the received commands
		* The SourceModelBase class already handles the common commands. Here you have to manage the specific ones.
		*/
		void UpdateCommandSource(BRTConnectivity::CCommand &) override {

		}

		////
		


		////



		//////////////
		// Attributes
		//////////////
		BRTProcessing::CAmbisonicSoundFieldRotator ambisonicSoundFiledRotator;
	};
}
#endif
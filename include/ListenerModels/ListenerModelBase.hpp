/**
* \class CListenerModelBase
*
* \brief Declaration of CListenerModelBase class
* \date	June 2023
*
* \authors 3DI-DIANA Research Group (University of Malaga), in alphabetical order: M. Cuevas-Rodriguez, D. Gonzalez-Toledo, L. Molina-Tanco, F. Morales-Benitez ||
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

#ifndef _CLISTENER_MODEL_BASE_H_
#define _CLISTENER_MODEL_BASE_H_

#include <memory>
#include <Base/ModelBase.hpp>
#include <Common/CommonDefinitions.hpp>
#include <ServiceModules/SphericalInterpolatedFIRTable.hpp>
#include <ServiceModules/SphericalSOSTable.hpp>
#include <ServiceModules/SphericalFIRTable.hpp>
#include <Common/AudioMixer.hpp>

namespace BRTServices {
	class CSphericalInterpolatedFIRTable;
}

namespace BRTListenerModel {	
	/**
	 * @brief This class looks for a method of identifying each model, so that we can then know which methods are called. 
	 * It is actually a provisional solution.
	 */
	class TListenerModelcharacteristics {
		bool supportHRTF;
		bool supportBRIR;
		bool ambisonic;
		
		bool nearFieldCompensation;
		bool parallaxCorrection;
		bool itdSimulation;

		bool configurableSpatialisation;
		bool configurableInterpolation;

		bool distanceAttenuation;
	
	public:		
		TListenerModelcharacteristics() 
			: supportHRTF{ false }
			, supportBRIR{ false }
			, ambisonic{ false }
			, nearFieldCompensation{ false }
			, parallaxCorrection{ false }
			, itdSimulation{ false }
			, configurableSpatialisation{ false }
			, configurableInterpolation{ false }
			, distanceAttenuation { false } { }
		
		TListenerModelcharacteristics(bool _supportHRTF, bool _supportBRIR, bool _ambisonic, bool _nearFieldCompensation, bool _parallaxCorrection, bool _itdSimulation, bool _configurableSpatialisation, bool _configurableInterpolation, bool _distanceAttenuation) 
			: supportHRTF{ _supportHRTF }
			, supportBRIR{ _supportBRIR }
			, ambisonic{ _ambisonic }
			, nearFieldCompensation{ _nearFieldCompensation }
			, parallaxCorrection{ _parallaxCorrection }
			, itdSimulation{ _itdSimulation }
			, configurableSpatialisation{ _configurableSpatialisation }
			, configurableInterpolation{ _configurableInterpolation }
			, distanceAttenuation { _distanceAttenuation }
		{}

		bool SupportHRTF() { return supportHRTF; }
		bool SupportBRIR() { return supportBRIR; }
		bool IsAmbisonic() { return ambisonic; }
		bool SupportNearFieldCompensation() { return nearFieldCompensation; }
		bool SupportParallaxCorrection() { return parallaxCorrection; }
		bool SupportITDSimulation() { return itdSimulation; }
		bool SupportConfigurableSpatialisation() { return configurableSpatialisation; }
		bool SupportConfigurableInterpolation() { return configurableInterpolation; }
		bool SupportDistanceAttenuation() { return distanceAttenuation; }
	};


	class CListenerModelBase : public BRTBase::CModelBase {
	public:
		

		// Virtual Methods
		virtual ~CListenerModelBase() {}		
		
		virtual bool SetHRTF(std::shared_ptr<BRTServices::CServicesBase> _listenerHRTF) { return false; };
		virtual std::shared_ptr<BRTServices::CServicesBase> GetHRTF() const { return nullptr; }	
		virtual void RemoveHRTF() {};		

		virtual bool SetNearFieldCompensationFilters(std::shared_ptr< BRTServices::CSphericalSOSTable > _listenerILD) { return false; };
		virtual std::shared_ptr < BRTServices::CSphericalSOSTable> GetNearFieldCompensationFilters() const { return nullptr; }
		virtual void RemoveNearFierldCompensationFilters() {};
				
		virtual bool SetHRBRIR(std::shared_ptr<BRTServices::CServicesBase> _listenerBRIR) { return false; };		        
		virtual std::shared_ptr<BRTServices::CServicesBase> GetHRBRIR() const { return nullptr; };		
		virtual void RemoveHRBRIR() {};		
		
		virtual void EnableITDSimulation() {};
		virtual void DisableITDSimulation() {};
		virtual bool IsITDSimulationEnabled() { return false; }

		virtual void EnableNearFieldEffect() {};
		virtual void DisableNearFieldEffect() {};
		virtual bool IsNearFieldEffectEnabled() { return false; }
		
		virtual void EnableNearFieldCrossfade() { };
		virtual void DisableNearFieldCrossfade() { };
		virtual bool IsNearFieldCrossfadeEnabled() { return false; }

		virtual void EnableSpatialization() {};
		virtual void DisableSpatialization() {};
		virtual bool IsSpatializationEnabled() { return false; }

		virtual void EnableInterpolation() {};
		virtual void DisableInterpolation() {};
		virtual bool IsInterpolationEnabled() { return false; }

		virtual void EnableParallaxCorrection() {};
		virtual void DisableParallaxCorrection() {};
		virtual bool IsParallaxCorrectionEnabled() { return false; }

		virtual bool SetAmbisonicOrder(int _ambisonicOrder) { return false; }
		virtual int GetAmbisonicOrder() { return 0; }
		virtual bool SetAmbisonicNormalization(Common::TAmbisonicNormalization _ambisonicNormalization) { return false; }
		virtual bool SetAmbisonicNormalization(const std::string & _ambisonicNormalization) { return false; }
		virtual Common::TAmbisonicNormalization GetAmbisonicNormalization() { return Common::TAmbisonicNormalization::none; }
		
		virtual void EnableDistanceAttenuation() {};
		virtual void DisableDistanceAttenuation() {};
		virtual bool IsDistanceAttenuationEnabled() { return false; }
		virtual bool SetDistanceAttenuationFactor(float _distanceAttenuationFactorDB) { return false; }
		virtual float GetDistanceAttenuationFactor() { return 0; }
		
		virtual bool ConnectSoundSource(const std::string & _sourceID) { return false; }
		virtual bool DisconnectSoundSource(const std::string & _sourceID) { return false; }	
		
		virtual bool ConnectSoundSource(std::shared_ptr<BRTSourceModel::CSourceModelBase> _source) { return false; }		
		virtual bool DisconnectSoundSource(std::shared_ptr<BRTSourceModel::CSourceModelBase> _source) { return false; }	

		virtual bool ConnectEnvironmentModel(const std::string & _environmentModelID) { return false; };
		virtual bool DisconnectEnvironmentModel(const std::string & _environmentModelID) { return false; };

		virtual bool ConnectListenerTransform(const std::string _listenerID) {return false; }
		virtual bool DisconnectListenerTransform(const std::string _listenerID) { return false; }
		
		virtual std::string GetListenerID() { return GetIDEntryPoint("listenerID")->GetData(); }
		
		// Class Methods
		CListenerModelBase(std::string _listenerModelID, TListenerModelcharacteristics _listenerCharacteristics) 
			: CModelBase(_listenerModelID)
			, listenerCharacteristics{ _listenerCharacteristics }
			, leftChannelMixer(globalParameters.GetBufferSize())
			, rightChannelMixer(globalParameters.GetBufferSize())
			{											
			//leftChannelMixer = Common::CAudioMixer(globalParameters.GetBufferSize());
			//rightChannelMixer = Common::CAudioMixer(globalParameters.GetBufferSize());

			CreateSamplesEntryPoint("leftEar");		// TODO is this necessary?
			CreateSamplesEntryPoint("rightEar");	// TODO is this necessary?								
			//CreateTransformExitPoint();				// TODO is this necessary?
			CreateIDExitPoint();
			
			CreateSamplesExitPoint("leftEar");
			CreateSamplesExitPoint("rightEar");
			CreateIDEntryPoint("listenerID");
			CreateIDEntryPoint("binauralFilterID");
			GetIDExitPoint()->sendData(modelID);						
			CreateCommandEntryPoint();
		}
						
		/**
		 * @brief Send the model ID by the ID exit point
		 */			
		void SendMyID() { GetIDExitPoint()->sendData(modelID); }
		
		
		/**
		* @brief Get listener model characteristics
		* @return Return characteristics
		*/
		TListenerModelcharacteristics GetListenerModelCharacteristics() const { return listenerCharacteristics; }
		
		/**
		 * @brief Check if this listener model is already connected to a listener or a binaural filter
		 * @return True if connected, false otherwise
		 */ 
		bool IsAlreadyConnected() {
			return IsConnectedToListener() || IsConnectedToBinauralFilter();
		}

		/////////////////////		
		// Update Callbacks
		/////////////////////
				
		/**
		 * @brief Implementation of CAdvancedEntryPointManager virtual method
		 * @param _entryPointId entryPoint ID
		*/
		
		bool OneEntryPointOneDataReceived(std::string _entryPointId) override{
			bool result = false;
			if (_entryPointId == "leftEar") {								
				CMonoBuffer<float> newBuffer = GetSamplesEntryPoint("leftEar")->GetData();								
				result = leftChannelMixer.AddBuffer(newBuffer);
			}
			else if (_entryPointId == "rightEar") {				
				CMonoBuffer<float> newBuffer = GetSamplesEntryPoint("rightEar")->GetData();								
				result = rightChannelMixer.AddBuffer(newBuffer);
			} else {			
				//nothing
			}
			return result;
		}

		/**
		 * @brief Implementation of CAdvancedEntryPointManager virtual method
		*/
		void AllEntryPointsAllDataReady() override{
			
			CMonoBuffer<float> leftChannelBuffer(globalParameters.GetBufferSize());
			CMonoBuffer<float> rightChannelBuffer(globalParameters.GetBufferSize());

			leftChannelMixer.GetMixedBuffer(leftChannelBuffer);
			rightChannelMixer.GetMixedBuffer(rightChannelBuffer);

			leftChannelBuffer.ApplyGain(gain);
			rightChannelBuffer.ApplyGain(gain);
			
			GetSamplesExitPoint("leftEar")->sendData(leftChannelBuffer);
			GetSamplesExitPoint("rightEar")->sendData(rightChannelBuffer);
			//leftDataReady = false;
			//rightDataReady = false;
						           
		}
		
		/**
		 * @brief When there are no inputs, the model sends empty buffers
		 */
		void ProcessModelWithoutInputsSamples() { 
			if (GetSamplesEntryPoint("leftEar")->GetConnections() == 0) { 
				CMonoBuffer<float> newBuffer(globalParameters.GetBufferSize());
				GetSamplesExitPoint("leftEar")->sendData(newBuffer);
			}
			if (GetSamplesEntryPoint("rightEar")->GetConnections() == 0) {
				CMonoBuffer<float> newBuffer(globalParameters.GetBufferSize());
				GetSamplesExitPoint("rightEar")->sendData(newBuffer);
			}						
		}

		void UpdateCommand() override {						
			// It is only executed if the listener model that derives from this one does not implement this method. 
			BRTConnectivity::CCommand command = GetLastReceivedCommand();			
			if (command.GetCommand() == BRTConnectivity::CCommandList::COMMAND_OVERALL_STOP) {
				ResetMixerBuffers();
			}
		}

	protected:
		void ResetMixerBuffers() {
			leftChannelMixer.ResetBuffer();
			rightChannelMixer.ResetBuffer();
		}
	private:		
		TListenerModelcharacteristics listenerCharacteristics;
						
		Common::CGlobalParameters globalParameters;		
		
		Common::CAudioMixer leftChannelMixer;
		Common::CAudioMixer rightChannelMixer;

		//////////////////////////
		// Private Methods
		/////////////////////////
		/**
		 * @brief Check if this listener model is connected to a listener
		 * @return True if connected, false otherwise
		 */
		bool IsConnectedToListener() {
			std::string _listenerID = GetIDEntryPoint("listenerID")->GetData();
			if (_listenerID != "") {
				return true;
			}
			return false;
		}

		/**
		 * @brief Check if this listener model is connected to a binaural filter
		 * @return True if connected, false otherwise
		 */
		bool IsConnectedToBinauralFilter() {
			std::string _binauralFilterID = GetIDEntryPoint("binauralFilterID")->GetData();
			if (_binauralFilterID != "") {
				return true;
			}
			return false;
		}
		
		///**
		// * @brief Mix the new buffer received with the contents of the buffer.
		//*/				
		bool MixEarBuffers(CMonoBuffer<float>& buffer, const CMonoBuffer<float>& newBuffer) {			
			if (newBuffer.size() != 0) {
				buffer += newBuffer;
				return true;
			}
			return false;
		}

		void InitBuffer(CMonoBuffer<float>& buffer) {
			buffer = CMonoBuffer<float>(globalParameters.GetBufferSize());
		}
	};
}
#endif
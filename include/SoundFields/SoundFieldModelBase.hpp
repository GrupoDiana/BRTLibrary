/**
* \class CSoundFieldModelBase
*
* \brief Declaration of CSoundFieldModelBase class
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

#ifndef _SOUND_FIELD_MODEL_BASE_HPP
#define _SOUND_FIELD_MODEL_BASE_HPP


#include <vector>
#include <mutex>
#include <memory>
#include <Common/ErrorHandler.hpp>
#include <Connectivity/BRTConnectivity.hpp>
#include <Connectivity/CommandList.hpp>

/// Forward declarations
namespace BRTBase {
	class CBRTManager; 
}


namespace BRTSoundFields {
	
	enum TSoundFieldType { Native, PuntualSource };	
	
	class CSoundFieldModelBase : public BRTConnectivity::CBRTConnectivity {				
			
		enum TState { Waiting, inputBufferReceived, Processing, Processed };

	public:		
		virtual ~CSoundFieldModelBase() { }						
		virtual void ProcessInputSamples() = 0;		
		virtual void UpdateCommandSource(BRTConnectivity::CCommand & command) = 0;
		
		virtual void UpdateSoundFieldTransform(const Common::CTransform & _transform) { }
		
		//virtual bool SetABIR(std::shared_ptr<BRTServices::CServicesBase> _directivity) {	return false; }
		//virtual bool SetABIR(std::shared_ptr<BRTServices::CServicesBase> _directivity, bool _enabled) { return false; }		
		//virtual std::shared_ptr<BRTServices::CServicesBase> GetABIR() { return nullptr; }
		//virtual bool RemoveABIR(std::shared_ptr<BRTServices::CServicesBase> _expected = nullptr) { return false;	}		
		//virtual bool SetDirectivityEnable(bool _enabled) {	return false; }
		//virtual bool IsDirectivityEnabled() { return false; }		

		virtual void ResetBuffers() {};

		CSoundFieldModelBase(std::string _soundFieldID, TSoundFieldType _soundFieldType)
			: state { TState::Waiting }			
			, soundFieldID { _soundFieldID }
			, soundFieldType { _soundFieldType }			
			, soundFieldTransform { Common::CTransform() }
			, ambisonicOrder { 0 }
			, gain {1.0f} {
			
			//CreateSamplesExitPoint("samples");
			CreateMultipleSamplesExitPoint("ambisonicChannels");
			CreateTransformExitPoint();			
			CreateIDExitPoint();
			GetIDExitPoint()->sendData(soundFieldID);

			CreateCommandEntryPoint();
		}
				
		/**
		 * @brief Set audio frame buffers
		 * @param _buffer samples buffer
		 */
		void SetBuffer(const std::vector<CMonoBuffer<float>>& _buffer) { 
			inputBuffers = _buffer; 			
			state = TState::inputBufferReceived;
		}

		/**
		 * @brief Get the last audio frame buffer
		 * @return last samples buffer
		 */
		std::vector < CMonoBuffer<float>> & GetBuffer() {
			return inputBuffers;			
		}
				
		/**
		 * @brief Get the current source transform
		 * @return Source transform
		 */		
		Common::CTransform GetSoundFieldTransform() const {
			std::lock_guard<std::mutex> lock(transformMutex);
			return soundFieldTransform;
		}
				
		float GetGain() const {
			std::lock_guard<std::mutex> lock(gainMutex);
			return gain;
		}

		/**
		 * @brief Get the source ID
		 * @return Source ID
		 */ 
		std::string GetID() { 
			return soundFieldID; 
		}
		
		/**
		 * @brief Get wich type of source is
		 * @return Source type
		 */
		TSoundFieldType GetSoundFieldType() {
			return soundFieldType;
		}
			

				
	private:	

		//////////////
		// Methods
		//////////////				

		void SetGain(float _gain) {
			std::lock_guard<std::mutex> lock(gainMutex);
			gain = _gain;
		}
		

		/**
		 * @brief Set the data ready flag. Internal use only.
		 */
		void PropagateSamples() {
			if (state == TState::Waiting) {
				// Set an empty buffer to continue
				SetBuffer(std::vector<CMonoBuffer<float>>(CalculateNumberOfAmbisonicChannels(ambisonicOrder), CMonoBuffer<float>(globalParameters.GetBufferSize())));				
			}
			state = TState::Processing;
			ProcessInputSamples();
		}

		/**
		 * @brief Set the data ready flag. Internal use only.		 
		 */
		void operator()() {
			PropagateSamples();
		}


		int CalculateNumberOfAmbisonicChannels(int _order) {
			return (_order + 1) * (_order + 1);
		}

		/**
		* @brief Manages the reception of new data by an entry point. 
		* Only entry points that have a notification make a call to this method.
		*/
		void UpdateEntryPointData(std::string entryPointID) override {
			/*if (entryPointID == "samples")
				ProcessInputSamples();*/
		}

		/**
		 * @brief Manages the reception of new command by an entry point.
		 */
		void UpdateCommand() override {

			std::lock_guard<std::mutex> l(processMutex);
			
			BRTConnectivity::CCommand command = GetLastReceivedCommand();
			if (command.isNull() || command.GetCommand().empty()) {
				return;
			}

			if (IsToMySoundSource(command.GetStringParameter(BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID))) {
				
				/*if (command.GetCommand() == BRTConnectivity::CCommandList::COMMAND_SOUNDFIELD_SET_LOCATION) {
					Common::CVector3 location = command.GetVector3Parameter(BRTConnectivity::CCommand::FIELD_CONTENT_LOCATION);
					Common::CTransform soundFieldTransform = GetSoundFieldTransform();
					soundFieldTransform.SetPosition(location);
					SetSoundFieldTransform(soundFieldTransform);*/

				if (command.GetCommand() == BRTConnectivity::CCommandList::COMMAND_SOUNDFIELD_SET_ORIENTATION) {
					Common::CVector3 orientationYawPitchRoll = command.GetVector3Parameter(BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_YPR);
					Common::CQuaternion TOrientation;
					TOrientation = TOrientation.FromYawPitchRoll(orientationYawPitchRoll.x, orientationYawPitchRoll.y, orientationYawPitchRoll.z);

					Common::CTransform soundFieldTransform = GetSoundFieldTransform();
					soundFieldTransform.SetOrientation(TOrientation);
					SetSoundFieldTransform(soundFieldTransform);
					
				} else if (command.GetCommand() == BRTConnectivity::CCommandList::COMMAND_SOUNDFIELD_SET_ORIENTATION_QUATERNION) {
					Common::CQuaternion TOrientation = command.GetQuaternionParameter(BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_QUATERNION);
					Common::CTransform soundFieldTransform = GetSoundFieldTransform();
					soundFieldTransform.SetOrientation(TOrientation);
					SetSoundFieldTransform(soundFieldTransform);

				} else if (command.GetCommand() == BRTConnectivity::CCommandList::COMMAND_SOUNDFIELD_SET_TRANSFORM) {
					Common::CTransform transform;
					transform.SetPosition(command.GetVector3Parameter(BRTConnectivity::CCommand::FIELD_CONTENT_LOCATION));
					transform.SetOrientation(command.GetQuaternionParameter(BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_QUATERNION));
					SetSoundFieldTransform(transform);

				} else if (command.GetCommand() == BRTConnectivity::CCommandList::COMMAND_SOUNDFIELD_SET_GAIN) {
					SetGain(command.GetFloatParameter(BRTConnectivity::CCommand::FIELD_CONTENT_GAIN));
				}
			}

			UpdateCommandSource(command);
		}
				
		////////////////
		// Attributes
		////////////////
		std::string soundFieldID;		
		TSoundFieldType soundFieldType;		

		TState state;		
		
		//CMonoBuffer<float> inputBuffer;	
		//CMonoBuffer<float> outputBuffer;	
		std::vector<CMonoBuffer<float>> inputBuffers;		 //AmbisonicSoundField
		std::vector<CMonoBuffer<float>> outputBuffers;		//AmbisonicSoundField;

		//std::vector<CMonoBuffer<float>> soundFieldAmbisonicChannels;		
		//int ambisonicOrder;

		Common::CTransform soundFieldTransform;		
		Common::CGlobalParameters globalParameters;		
		float gain;

		mutable std::mutex gainMutex;
		mutable std::mutex transformMutex;
		
		friend class BRTBase::CBRTManager; 

	protected:
		
		/*void SetAmbisonicOrder(int _order) {
			std::lock_guard<std::mutex> lock(mutex);
			ambisonicOrder = _order;			
			inputBuffers.resize(CalculateNumberOfAmbisonicChannels(ambisonicOrder));
			outputBuffers.resize(CalculateNumberOfAmbisonicChannels(ambisonicOrder));
		}*/

		/*int GetAmbisonicOrder() {
			std::lock_guard<std::mutex> lock(mutex);
			return ambisonicOrder;
		}*/
		/*int GetNumberOfAmbisonicChannels() {			
			std::lock_guard<std::mutex> lock(mutex);
			return soundFieldAmbisonicChannels.size();			
		}*/

		/**
		 * @brief Set the data for a specific ambisonic channel. The channel index must be within the range of the current ambisonic order.
		 * The channel order has to be ACN format.
		 * @param channel Channel index (0-based) to set the data for. Must be less than (ambisonicOrder + 1)^2.
		 * @param data 
		 * @return 
		 */
		bool SetAmbisonicChannel(int channel, const CMonoBuffer<float> & data) {
			std::lock_guard<std::mutex> lock(processMutex);
			//if (!setupDone) return;

			if (channel < 0 || channel >= inputBuffers.size()) {
				SET_RESULT(RESULT_ERROR_OUTOFRANGE, "Channel index out of range");
				return false;
			}			
			inputBuffers[channel] = data;
			return true;
		}

		/**
		 * @brief Set the source transform and send it to the exit point. This method is thread-safe.
		 * @param _transform 
		 */
		void SetSoundFieldTransform(const Common::CTransform & _transform) {
			Common::CTransform transformToPublish = _transform;

			{
				std::lock_guard<std::mutex> lock(transformMutex);
				soundFieldTransform = transformToPublish;
				UpdateSoundFieldTransform(soundFieldTransform);
			}			
			GetTransformExitPoint()->sendData(transformToPublish);
		}

		/**
		 * @brief Get the input buffer with gain applied. If gain is 1.0, returns the original input buffer.
		 * Requires the source processing mutex to have been acquired
		 * @return Reference to the input buffer with gain applied
		 */
		std::vector<CMonoBuffer<float>> GetInputBufferWithGain() {
			std::vector<CMonoBuffer<float>> buffer = inputBuffers;
			for (auto & channelBuffer : buffer) {
				channelBuffer.ApplyGain(GetGain());
			}			
			return buffer;
		}
		
		/**
		 * @brief Set the output buffer
		 * @param _buffer Buffer to be sent
		 */
		void SetOutputBuffer(std::vector<CMonoBuffer<float>> & _buffer) {
			outputBuffers = _buffer;
			state = TState::Processed;
		}

		/**
		 * @brief Send the data to the exit point
		 * @param _buffer Buffer to be sent
		 */
		void PropagateBuffer() {
			if (state != TState::Processed) {			
				SET_RESULT(RESULT_ERROR_NOTALLOWED, "Trying to propagate buffer before processing it.");
				return;
			}
			//GetSamplesExitPoint("samples")->sendData(outputBuffer);
			GetMultipleSamplesVectorExitPoint("ambisonicChannels")->sendData(outputBuffers);
			state = TState::Waiting;
		}

		/*void PropageteInputBuffer() {
			if (state != TState::Processing) {
				SET_RESULT(RESULT_ERROR_NOTALLOWED, "Trying to propagate input buffer before receiving it.");
				return;
			}
			
			CMonoBuffer<float> bufferToSend = GetInputBufferWithGain();
			state = TState::Processed;
			GetSamplesExitPoint("samples")->sendData(bufferToSend);
			state = TState::Waiting;
		}*/

		///**
		// * @brief Send the data to the exit point
		// * @param _buffer Buffer to be sent
		// */
		//void PropagateBuffer(CMonoBuffer<float> & _buffer) {
		//	GetSamplesExitPoint("samples")->sendData(_buffer);
		//	inputBufferReceived = false;
		//}
		
		/**
		 * @brief Set the source type
		 * @param _sourceType 
		 */
		/*void SetAsVirtualSource() {
			virtualSource = true;
		}*/
		

		/**
		 * @brief Check if the command is for this source
		 * @param _sourceID Source ID
		 * @return True if the command is for this source
		 */
		bool IsToMySoundSource(std::string _sourceID) {
			return GetID() == _sourceID;
		}

		////////////////
		// Attributes
		////////////////
		mutable std::mutex processMutex; // To avoid access collisions	
		
		int ambisonicOrder;
	};
}
#endif

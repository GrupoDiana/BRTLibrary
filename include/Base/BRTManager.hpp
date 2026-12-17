/**
* \class CBRTManager
*
* \brief Declaration of CBRTManager class
* \date	June 2023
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

#ifndef _BRT_MANAGER_
#define _BRT_MANAGER_

#include <algorithm>
#include <mutex>
#include <thread>
#include <deque>
#include <utility>
#include "Connectivity/ExitPoint.hpp"
#include <Connectivity/Command.hpp>
#include <Connectivity/CommandList.hpp>
#include "SourceModels/SourceModelBase.hpp"
#include "ListenerBase.hpp"
#include "ListenerModels/ListenerModelBase.hpp"
#include "EnvironmentModels/EnvironmentModelBase.hpp"
#include "BilateralFilterModels/BilateralFilterModelBase.hpp"
#include "SoundFields/SoundFieldModelBase.hpp"
#include "third_party_libraries/nlohmann/json.hpp"

namespace BRTEnvironmentModel {
	class CVirtualSourceManager;
}

namespace BRTListenerModel {
	class CListenerDirectHRTFConvolutionModel;
	class CListenerDirectBRIRConvolutionModel;
	class CListenerAmbisonicVirtualLoudspeakersModel;
	class CListenerAmbisonicReverberantVirtualLoudspeakersModel;
}

namespace BRTBase {
	using json = nlohmann::json;
		
	class CListener;

	class CBRTManager {

		struct CProcessingContext {
			CBRTManager * manager;
			CProcessingContext * previous;

			static CProcessingContext *& Current() {
				static thread_local CProcessingContext * current = nullptr;
				return current;
			}

			explicit CProcessingContext(CBRTManager * _manager)
				: manager(_manager)
				, previous(Current()) {
				Current() = this;
			}

			~CProcessingContext() noexcept {
				Current() = previous;
			}

			CProcessingContext(const CProcessingContext &) = delete;
			CProcessingContext & operator=(const CProcessingContext &) = delete;
		};

		struct CCommandDispatchContext {
			CBRTManager * manager;
			CCommandDispatchContext * previous;

			static CCommandDispatchContext *& Current() {
				static thread_local CCommandDispatchContext * current = nullptr;
				return current;
			}

			explicit CCommandDispatchContext(CBRTManager * _manager)
				: manager(_manager)
				, previous(Current()) {
				Current() = this;
			}

			~CCommandDispatchContext() noexcept {
				Current() = previous;
			}

			CCommandDispatchContext(const CCommandDispatchContext &) = delete;
			CCommandDispatchContext & operator=(const CCommandDispatchContext &)= delete;
		};
		
	public:
		CBRTManager()
			: initialized { false }
			, setupModeActivated { false }
			, multiThreadingEnabled { false }
			, commandBroadcastActive { false }
		{
			commandsExitPoint = std::make_shared<BRTConnectivity::CExitPointCommand>(static_cast<std::string>(Common::COMMAND_EXIT_POINT_ID));
		}

		/**
		 * @brief Starts the configuration mode, where you can create/destroy and connect/disconnect modules.
		*/
		void BeginSetup() {
			std::lock_guard<std::mutex> l(mutex);
			setupModeActivated = true;
		}

		/**
		 * @brief Ends the library configuration mode. Out of this mode you must not create and connect modules. 
		 * This method is unfinished, it should check that all connections are correctly made. For now it is up to the user not to leave modules floating around.
		 * @return Right now always returns true
		*/
		bool EndSetup() {
			std::lock_guard<std::mutex> l(mutex);
			bool control = false;
			if (setupModeActivated) {
				//TODO Check the connections if they are OK return true
				control = true;
				initialized = true;
				setupModeActivated = false;
			}
			return control;
		}

		void EnableMultiThreading(bool _enable) {
			std::lock_guard<std::mutex> l(mutex);
			multiThreadingEnabled = _enable;
		}

		/**
		 * @brief 
		 * @param _listenerID 
		 * @return 
		 */
		template <typename T>
		std::shared_ptr<T> CreateListener(const std::string & _listenerID) {
			try {
				if (!setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "BRT library is not in configuration mode");
					return nullptr;
				}
				auto it = std::find_if(listeners.begin(), listeners.end(), [&_listenerID](std::shared_ptr<CListenerBase> & listenerItem) { return listenerItem->GetID() == _listenerID; });
				if (it != listeners.end()) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "A Listener with such an ID already exists.");
					return nullptr;
				}
				std::shared_ptr<T> newListener(new T(_listenerID, this));
				ConnectModulesCommand(newListener);
				listeners.push_back(newListener);
				SET_RESULT(RESULT_OK, "Listener created succesfully");
				return newListener;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Returns pointer to a listener found by its ID
		 * @tparam T Listener class model
		 * @param _listenerID listenerID
		 * @return Pointer to listener if exist, if not returns nullptr
		*/
		template <typename T>
		std::shared_ptr<T> GetListener(const std::string & _listenerID) {
			for (auto & it : listeners) {
				if (it->GetID() == _listenerID) {
					return it;
				}
			}
			return nullptr;
		}

		/**
		 * @brief Returns pointer to a listener found by its ID
		 * @tparam T Listener class model
		 * @param _listenerID listenerID
		 * @return Pointer to listener if exist, if not returns nullptr
		*/
		std::shared_ptr<CListener> GetListener(const std::string & _listenerID) {
			for (auto & it : listeners) {
				if (it->GetID() == _listenerID) {
					std::shared_ptr<BRTBase::CListener> _listener = std::dynamic_pointer_cast<BRTBase::CListener>(it);
					return _listener;
				}
			}
			return nullptr;
		}

		/**
		 * @brief Get a list of listener ID
		 * @return listener ID list
		 */
		std::vector<std::string> GetListenerIDs() {
			std::vector<std::string> listenerIDs;
			for (auto & it : listeners) {
				listenerIDs.push_back(it->GetID());
			}
			return listenerIDs;
		}

		/**
		 * @brief Creates a new source and returns a pointer it. This pointer is also saved in a vector.
		 * @tparam T It must be a source model, i.e. a class that inherits from the CSourceModelBase class.
		 * @param sourceID Source ID to be assigned to the source. It must be unique and cannot be changed.
		 * @return Returns the pointer to the source if it could be created, otherwise returns a null pointer.
		*/
		template <typename T>
		std::shared_ptr<T> CreateSoundSource(std::string _sourceID) {
			try {
				if (!setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "BRT library is not in configuration mode");
					return nullptr;
				}
				auto it = std::find_if(audioSources.begin(), audioSources.end(), [&_sourceID](std::shared_ptr<BRTSourceModel::CSourceModelBase> & sourceItem) { return sourceItem->GetID() == _sourceID; });
				if (it != audioSources.end()) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "A Source with such an ID already exists.");
					return nullptr;
				}
				std::shared_ptr<T> newSource(new T(_sourceID));
				ConnectModulesCommand(newSource);
				audioSources.push_back(newSource);
				SET_RESULT(RESULT_OK, "Sound source modelcreated succesfully");
				return newSource;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Returns pointer to a source found by its ID
		 * @tparam T Source class model
		 * @param _sourceID sourceID
		 * @return Pointer to source if exist, if not returns nullptr
		*/
		std::shared_ptr<BRTSourceModel::CSourceModelBase> GetSoundSource(const std::string & _sourceID) {
			return FindSoundSource(_sourceID);
		}

		/**
		 * @brief Delete a source
		 * @param _sourceID Identifier of the source to be deleted
		 * @return Returns true in case the source could have been deleted.
		*/
		bool RemoveSoundSource(std::string _sourceID) {
			if (!setupModeActivated) {
				return false;
			}
			auto it = std::find_if(audioSources.begin(), audioSources.end(), [&_sourceID](std::shared_ptr<BRTSourceModel::CSourceModelBase> & sourceItem) { return sourceItem->GetID() == _sourceID; });
			if (it != audioSources.end()) {
				DisconnectModulesCommand(*it);
				audioSources.erase(it);
				//it->reset();
				return true;
			}
			return false;
		}

		template <typename T>
		std::shared_ptr<T> CreateSoundField(std::string _soundFieldID, unsigned int _ambisonicOrder) {
			try {
				if (!setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "BRT library is not in configuration mode");
					return nullptr;
				}
				auto it = std::find_if(soundFields.begin(), soundFields.end(), [&_soundFieldID](std::shared_ptr<BRTSoundFields::CSoundFieldModelBase> & soundFieldItem) { return soundFieldItem->GetID() == _soundFieldID; });
				if (it != soundFields.end()) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "A Sound Field with such an ID already exists.");
					return nullptr;
				}
				std::shared_ptr<T> newSoundField(new T(_soundFieldID, _ambisonicOrder));
				ConnectModulesCommand(newSoundField);
				soundFields.push_back(newSoundField);
				SET_RESULT(RESULT_OK, "Sound field model created successfully");
				return newSoundField;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Creates a new listener and returns a pointer to it. This listener pointer is also saved in a vector.
		 * @tparam T It must be a listener model, i.e. a class that inherits from the CListenerModelBase class.
		 * @param _listenerID Listener ID to be assigned to the listener. It must be unique and cannot be changed.
		 * @return Returns the pointer to the listener if it could be created, otherwise returns a null pointer.
		*/
		template <typename T>
		std::shared_ptr<T> CreateListenerModel(const std::string & _listenerID) {
			try {
				if (!setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "BRT library is not in configuration mode");
					return nullptr;
				}
				auto it = std::find_if(listenerModels.begin(), listenerModels.end(), [&_listenerID](std::shared_ptr<BRTListenerModel::CListenerModelBase> & listenerItem) { return listenerItem->GetModelID() == _listenerID; });
				if (it != listenerModels.end()) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "A listener with such an ID already exists.");
					return nullptr;
				}

				std::shared_ptr<T> newListener = std::make_shared<T>(_listenerID, this);
				ConnectModulesCommand(newListener);
				listenerModels.push_back(newListener);
				SET_RESULT(RESULT_OK, "Listener created succesfully");
				return newListener;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Returns pointer to a listener found by its ID
		 * @tparam T Listener class model
		 * @param _listenerID listenerID
		 * @return Pointer to listener if exist, if not returns nullptr
		*/
		template <typename T>
		std::shared_ptr<T> GetListenerModel(const std::string & _listenerModelID) {
			return FindModel(listenerModels, _listenerModelID);
		}

		/**
		 * @brief Get listener model IDs list 
		 * @return List of listener model IDs
		 */
		std::vector<std::string> GetListenerModelIDs() {
			std::vector<std::string> listenerIDs;
			for (auto & it : listenerModels) {
				listenerIDs.push_back(it->GetModelID());
			}
			return listenerIDs;
		}

		bool IsListenerModel(const std::string & _listenerModelID) {
			if (FindModel(listenerModels, _listenerModelID) != nullptr) {
				return true;
			}
			return false;
		}

		/**
		 * @brief Creates a new environment and returns a pointer to it. The brtmanager does NOT save the pointer.
		 * @tparam T It must be a environment module, i.e. a class that inherits from the CEnvironmentBase class.
		 * @return Returns the pointer to the environment if it could be created, otherwise returns a null pointer.
		*/
		template <typename T>
		std::shared_ptr<T> CreateEnvironment(const std::string & _environmentID) {

			try {
				if (!setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "BRT library is not in configuration mode");
					return nullptr;
				}
				auto it = std::find_if(environmentModels.begin(), environmentModels.end(),
					[&_environmentID](std::shared_ptr<BRTEnvironmentModel::CEnviromentModelBase> & environmentItem) { return environmentItem->GetModelID() == _environmentID; });
				if (it != environmentModels.end()) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "A environment with such an ID already exists.");
					return nullptr;
				}

				std::shared_ptr<T> newEnvironment = std::make_shared<T>(_environmentID, this);
				ConnectModulesCommand(newEnvironment);
				environmentModels.push_back(newEnvironment);
				SET_RESULT(RESULT_OK, "Environment created succesfully");
				return newEnvironment;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		template <typename T>
		std::shared_ptr<T> GetEnvironmentModel(const std::string & _environmentModelID) {
			return FindModel(environmentModels, _environmentModelID);
		}

		bool IsEnvironmentModel(const std::string & _environmentModelID) {
			if (FindModel(environmentModels, _environmentModelID) != nullptr) {
				return true;
			}
			return false;
		}

		std::vector<std::string> GetEnvironmentModelIDs() {
			std::vector<std::string> environmentIDs;
			for (auto & it : environmentModels) {
				environmentIDs.push_back(it->GetModelID());
			}
			return environmentIDs;
		}

		/**
		 * @brief Creates a new processor and returns a pointer to it. The brtmanager does NOT save the pointer.
		 * @tparam T It must be a procesor module, i.e. a class that inherits from the CProcessorBase class.
		 * @return Returns the pointer to the procesor if it could be created, otherwise returns a null pointer.
		*/
		template <typename T>
		std::shared_ptr<T> CreateProcessor() {
			if (!setupModeActivated) {
				return nullptr;
			}
			try {
				std::shared_ptr<T> newProcessor = std::make_shared<T>();
				ConnectModulesCommand(newProcessor);
				SET_RESULT(RESULT_OK, "Processor created succesfully");
				return newProcessor;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Creates a new processor and returns a pointer to it. The brtmanager does NOT save the pointer.
		 * @tparam T It must be a procesor module, i.e. a class that inherits from the CProcessorBase class.
		 * @return Returns the pointer to the procesor if it could be created, otherwise returns a null pointer.
		*/
		template <typename T, typename U>
		std::shared_ptr<T> CreateProcessor(U data) {
			if (!setupModeActivated) {
				return nullptr;
			}
			try {
				std::shared_ptr<T> newProcessor = std::make_shared<T>(data);
				ConnectModulesCommand(newProcessor);
				SET_RESULT(RESULT_OK, "Processor created succesfully");
				return newProcessor;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Delete a listener
		 * @param _listenerID Identifier of the listener to be deleted
		 * @return Returns true in case the listener could have been deleted.
		*/
		bool RemoveListener(std::string _listenerID) {
			if (!setupModeActivated) {
				return false;
			}
			auto it = std::find_if(listenerModels.begin(), listenerModels.end(), [&_listenerID](std::shared_ptr<BRTListenerModel::CListenerModelBase> & listenerItem) { return listenerItem->GetModelID() == _listenerID; });
			if (it != listenerModels.end()) {
				DisconnectModulesCommand(*it);
				listenerModels.erase(it);
				it->reset();
				return true;
			}
			return false;
		}

		/**
		 * @brief Delete a processor
		 * @tparam T Processr type.
		 * @param _processor 
		 * @return Returns true in case the processor was deleted.
		*/
		template <typename T>
		bool RemoveProcessor(std::shared_ptr<T> _processor) {
			if (!setupModeActivated) {
				return false;
			}
			DisconnectModulesCommand(_processor);
			_processor.reset();
			return true;
		}

		/**
		 * @brief Creates a new binaural filter and returns a pointer to it. This binaural filter pointer is also saved in a vector.
		 * @tparam T It must be a binaural filter, i.e. a class that inherits from the CBinauralFilterBase class.
		 * @param _binauralFilterID ID to be assigned to the binaural filter. It must be unique and cannot be changed.
		 * @return Returns the pointer to the binaural filter if it could be created, otherwise returns a null pointer.
		*/
		template <typename T>
		std::shared_ptr<T> CreateBilateralFilter(const std::string & _binauralFilterID) {
			try {
				if (!setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "BRT library is not in configuration mode");
					return nullptr;
				}
				auto it = std::find_if(bilateralFilters.begin(), bilateralFilters.end(), [&_binauralFilterID](std::shared_ptr<BRTBilateralFilter::CBilateralFilterModelBase> & binauralFilterItem) { return binauralFilterItem->GetModelID() == _binauralFilterID; });
				if (it != bilateralFilters.end()) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "A binaural filter with such an ID already exists.");
					return nullptr;
				}

				std::shared_ptr<T> newBinauralFilter = std::make_shared<T>(_binauralFilterID, this);
				ConnectModulesCommand(newBinauralFilter);
				bilateralFilters.push_back(newBinauralFilter);
				SET_RESULT(RESULT_OK, "Binaural filter created succesfully");
				return newBinauralFilter;
			} catch (std::bad_alloc & ba) {
				ASSERT(false, RESULT_ERROR_BADALLOC, ba.what(), "");
				return nullptr;
			}
		}

		/**
		 * @brief Returns pointer to a listener found by its ID
		 * @tparam T Listener class model
		 * @param _listenerID listenerID
		 * @return Pointer to listener if exist, if not returns nullptr
		*/
		template <typename T>
		std::shared_ptr<T> GetBilateralFilter(const std::string & _bilateralFilterID) {
			return FindModel(bilateralFilters, _bilateralFilterID);
		}

		/**
		 * @brief Get binaural filter IDs list 
		 * @return List of bilateral filter IDs
		 */
		std::vector<std::string> GetBilateralFilterIDs() {
			std::vector<std::string> bilateralFilterIDs;
			for (auto & it : bilateralFilters) {
				bilateralFilterIDs.push_back(it->GetModelID());
			}
			return bilateralFilterIDs;
		}

		/**
		 * @brief Returns true if the binaural filter exists
		 * @param _binauralFilterID ID of the binaural filter to be checked
		 * @return true if the binaural filter exists, false otherwise
		 */
		bool IsBinauraFilter(const std::string & _binauralFilterID) {
			if (FindModel(bilateralFilters, _binauralFilterID) != nullptr) {
				return true;
			}
			return false;
		}

		///////////////////////////////////////////
		// MODULES CONNECTIONs
		///////////////////////////////////////////

		/**
		 * @brief Connects the Transform ExitPoint of one module to the Transform EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Transform exitpoint
		 * @param module2 Pointer to module having Transform entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		template <typename T, typename U>
		bool ConnectModuleTransform(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectPositionEntryTo(module1->GetTransformExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleTransform(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectPositionEntryTo(module1->GetTransformExitPoint(), entryPointID);
			return true;
		}

		/**
		 * @brief Disconnects the Transform ExitPoint of one module with the Transform EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Transform exitpoint
		 * @param module2 Pointer to module having Transform entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool DisconnectModuleTransform(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectPositionEntryTo(module1->GetTransformExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModuleTransform(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectPositionEntryTo(module1->GetTransformExitPoint(), entryPointID);
			return true;
		}

		template <typename T, typename U>
		bool ConnectModuleService(std::shared_ptr<T> module1, const std::string & exitPointID, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetServiceExitPoint(exitPointID), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleService(T * module1, const std::string & exitPointID, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetServiceExitPoint(exitPointID), entryPointID);
			return true;
		}

		/**
		 * @brief Connects the HRTF ExitPoint of one module to the HRTF EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having HRTF exitpoint
		 * @param module2 Pointer to module having HRTF entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		/*template <typename T, typename U>
		bool ConnectModuleHRTF(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectHRTFEntryTo(module1->GetHRTFExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleHRTF(T* module1, std::shared_ptr <U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectHRTFEntryTo(module1->GetHRTFExitPoint(), entryPointID);
			return true;
		}*/
		template <typename T, typename U>
		bool ConnectModuleHRTF(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetHRTFExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleHRTF(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetHRTFExitPoint(), entryPointID);
			return true;
		}
		/**
		 * @brief Disconnects the HRTF ExitPoint of one module with the HRTF EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having HRTF exitpoint
		 * @param module2 Pointer to module having HRTF entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/

		template <typename T, typename U>
		bool DisconnectModuleHRTF(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectServiceEntryTo(module1->GetHRTFExitPoint2(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModuleHRTF(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectServiceEntryTo(module1->GetHRTFExitPoint(), entryPointID);
			return true;
		}
		/**
		 * @brief Connects the BRIR ExitPoint of one module to the BRIR EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having HRTF exitpoint
		 * @param module2 Pointer to module having HRTF entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		template <typename T, typename U>
		bool ConnectModuleHRBRIR(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetHRBRIRExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleHRBRIR(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetHRBRIRExitPoint(), entryPointID);
			return true;
		}

		/**
		 * @brief Disconnects the HRTF ExitPoint of one module with the HRTF EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having HRTF exitpoint
		 * @param module2 Pointer to module having HRTF entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool DisconnectModuleHRBRIR(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectServiceEntryTo(module1->GetHRBRIRExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModuleHRBRIR(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			//module2->disconnectHRBRIREntryTo(module1->GetHRBRIRExitPoint2(), entryPointID);
			module2->disconnectServiceEntryTo(module1->GetHRBRIRExitPoint(), entryPointID);
			return true;
		}

		template <typename T, typename U>
		bool ConnectModuleABIR(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetABIRExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleABIR(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectServiceEntryTo(module1->GetABIRExitPoint(), entryPointID);
			return true;
		}

		/**
		 * @brief Connects the ILD ExitPoint of one module to the ILD EntryPoint of another.
		 * @tparam T 
		 * @tparam U 
		 * @param module1 Module having ILD exitpoint
		 * @param module2 Module having ILD entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		template <typename T, typename U>
		bool ConnectModuleILD(std::shared_ptr<T> & module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			//module2->connectILDEntryTo(module1->GetILDExitPoint(), entryPointID);
			module2->connectServiceEntryTo(module1->GetSOSFilterExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleILD(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			//module2->connectILDEntryTo(module1->GetILDExitPoint(), entryPointID);
			module2->connectServiceEntryTo(module1->GetSOSFilterExitPoint(), entryPointID);
			return true;
		}
		/**
		 * @brief Disconnects the ILD ExitPoint of one module with the ILD EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having ILD exitpoint
		 * @param module2 Pointer to module having ILD entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool DisconnectModuleILD(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectServiceEntryTo(module1->GetSOSFilterExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModuleILD(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectServiceEntryTo(module1->GetSOSFilterExitPoint(), entryPointID);
			return true;
		}

		/**
		 * @brief Connects the ID ExitPoint of one module to the ID EntryPoint of another.
		 * @tparam T
		 * @tparam U
		 * @param module1 Module having ID exitpoint
		 * @param module2 Module having ID entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		template <typename T, typename U>
		bool ConnectModuleID(std::shared_ptr<T> module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectIDEntryTo(module1->GetIDExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleID(T * module1, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectIDEntryTo(module1->GetIDExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModuleID(std::shared_ptr<T> module1, U * module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectIDEntryTo(module1->GetIDExitPoint(), entryPointID);
			return true;
		}
		/**
		 * @brief Disconnects the ID ExitPoint of one module with the ID EntryPoint of another.
		 * @tparam T
		 * @tparam U
		 * @param module1 Module having ID exitpoint
		 * @param module2 Module having ID entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool DisconnectModuleID(std::shared_ptr<T> soundSourceModule, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectIDEntryTo(soundSourceModule->GetIDExitPoint(), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModuleID(T * soundSourceModule, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectIDEntryTo(soundSourceModule->GetIDExitPoint(), entryPointID);
			return true;
		}

		/**
		* @brief Connects the Samples ExitPoint of one module to the Samples EntryPoint of another.
		* @tparam T Type of module 1
		* @tparam U Type of module 2
		* @param module1 Pointer to module having Samples exitpoint
		* @param module2 Pointer to module having Samples entrypoint
		* @param entryPointID ID of entry point in module 2
		* @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		template <typename T, typename U>
		bool ConnectModulesSamples(std::shared_ptr<T> module1, std::string exitPointID, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectSamplesEntryTo(module1->GetSamplesExitPoint(exitPointID), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModulesSamples(std::shared_ptr<T> module1, std::string exitPointID, U * module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectSamplesEntryTo(module1->GetSamplesExitPoint(exitPointID), entryPointID);
			return true;
		}
		/**
		 * @brief Disconnects the Samples ExitPoint of one module with the Samples EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Samples exitpoint
		 * @param module2 Pointer to module having Samples entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool DisconnectModulesSamples(std::shared_ptr<T> module1, std::string exitPointID, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectSamplesEntryTo(module1->GetSamplesExitPoint(exitPointID), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModulesSamples(std::shared_ptr<T> module1, std::string exitPointID, U * module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectSamplesEntryTo(module1->GetSamplesExitPoint(exitPointID), entryPointID);
			return true;
		}

		/**
		 * @brief Connects the vector of multiples samples ExitPoint of one module to the vector of multiple samples EntryPoint of another.
		  * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Samples exitpoint
		 * @param module2 Pointer to module having Samples entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool ConnectModulesMultipleSamplesVectors(std::shared_ptr<T> module1, std::string exitPointID, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectMultipleSamplesVectorsEntryTo(module1->GetMultipleSamplesVectorExitPoint(exitPointID), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool ConnectModulesMultipleSamplesVectors(std::shared_ptr<T> module1, std::string exitPointID, U * module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->connectMultipleSamplesVectorsEntryTo(module1->GetMultipleSamplesVectorExitPoint(exitPointID), entryPointID);
			return true;
		}

		/**
		 * @brief Disconnects the vector of multiples samples ExitPoint of one module with the vector of multiples samples EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Samples exitpoint
		 * @param module2 Pointer to module having Samples entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T, typename U>
		bool DisconnectModulesMultipleSamplesVectors(std::shared_ptr<T> module1, std::string exitPointID, std::shared_ptr<U> module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectMultipleSamplesVectorsEntryTo(module1->GetMultipleSamplesVectorExitPoint(exitPointID), entryPointID);
			return true;
		}
		template <typename T, typename U>
		bool DisconnectModulesMultipleSamplesVectors(std::shared_ptr<T> module1, std::string exitPointID, U * module2, std::string entryPointID) {
			if (!setupModeActivated) return false;
			module2->disconnectMultipleSamplesVectorsEntryTo(module1->GetMultipleSamplesVectorExitPoint(exitPointID), entryPointID);
			return true;
		}

		/**
		 * @brief Connects the Command ExitPoint of one module to the Command EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Command exitpoint
		 * @param module2 Pointer to module having Command entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the connection. False in all other cases.
		*/
		template <typename T>
		bool ConnectModulesCommand(std::shared_ptr<T> & module1) {
			//if (!setupModeActivated) return false;
			module1->connectCommandEntryTo(commandsExitPoint);
			return true;
		}
		/**
		 * @brief Disconnects the Command ExitPoint of one module with the Command EntryPoint of another.
		 * @tparam T Type of module 1
		 * @tparam U Type of module 2
		 * @param module1 Pointer to module having Command exitpoint
		 * @param module2 Pointer to module having Command entrypoint
		 * @param entryPointID ID of entry point in module 2
		 * @return Returns true if it was possible to make the disconnection. False in all other cases.
		*/
		template <typename T>
		bool DisconnectModulesCommand(std::shared_ptr<T> & module1) {
			//if (!setupModeActivated) return false;
			module1->disconnectCommandEntryTo(commandsExitPoint);
			return true;
		}

		///////////////////////////
		// Source SET/GET METHODs
		//////////////////////////

		void SetSoundSourcePosition(const std::string & sourceID, const Common::CVector3 & position) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND, BRTConnectivity::CCommandList::COMMAND_SOURCE_SET_LOCATION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID, sourceID },
				{ BRTConnectivity ::CCommand::FIELD_CONTENT_LOCATION, { position.x, position.y, position.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetSoundSourceOrientationYPR(const std::string & sourceID, const Common::CVector3 & _orientationYPR) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND, BRTConnectivity::CCommandList::COMMAND_SOURCE_SET_ORIENTATION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID, sourceID },
				{ BRTConnectivity ::CCommand::FIELD_CONTENT_ORIENTATION_YPR, { _orientationYPR.x, _orientationYPR.y, _orientationYPR.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetSoundSourceOrientation(const std::string & sourceID, const Common::CQuaternion & orientation) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND, 
					BRTConnectivity::CCommandList::COMMAND_SOURCE_SET_ORIENTATION_QUATERNION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID, sourceID },
				{ BRTConnectivity ::CCommand::FIELD_CONTENT_ORIENTATION_QUATERNION, { orientation.w, orientation.x, orientation.y, orientation.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetSoundSourceTransform(const std::string & sourceID, const Common::CTransform & transform) {
			const auto position = transform.GetPosition();
			const auto orientation = transform.GetOrientation();

			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND, BRTConnectivity::CCommandList::COMMAND_SOURCE_SET_TRANSFORM },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID, sourceID },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LOCATION, { position.x, position.y, position.z } },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_QUATERNION, { orientation.w, orientation.x, orientation.y, orientation.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetSoundSourceGain(const std::string & sourceID, float linearGain) {

			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND,	BRTConnectivity::CCommandList::COMMAND_SOURCE_SET_GAIN },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID, sourceID },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_GAIN, linearGain }
			};

			ExecuteCommand(j.dump());
		}

		///////////////////////////
		// SondField SET/GET METHODs
		//////////////////////////
		void SetSoundSoundFieldOrientationYPR(const std::string & soundFieldID, const Common::CVector3 & _orientationYPR) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND, BRTConnectivity::CCommandList::COMMAND_SOUNDFIELD_SET_ORIENTATION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_SOURCE_ID, soundFieldID },
				{ BRTConnectivity ::CCommand::FIELD_CONTENT_ORIENTATION_YPR, { _orientationYPR.x, _orientationYPR.y, _orientationYPR.z } }
			};

			ExecuteCommand(j.dump());
		}


		/////////////////////////////
		// Listener SET/GET METHODs
		/////////////////////////////
		void SetListenerPosition(const std::string & listenerID, const Common::CVector3 & position) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND, BRTConnectivity::CCommandList::COMMAND_LISTENER_SET_LOCATION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LISTENER_ID, listenerID },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LOCATION, { position.x, position.y, position.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetListenerOrientation(const std::string & listenerID, const Common::CVector3 & _orientationYPR) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND,
					BRTConnectivity::CCommandList::COMMAND_LISTENER_SET_ORIENTATION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LISTENER_ID, listenerID },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_YPR, { _orientationYPR.x, _orientationYPR.y, _orientationYPR.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetListenerOrientation(const std::string & listenerID,	const Common::CQuaternion & orientation) {
			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND,	BRTConnectivity::CCommandList::COMMAND_LISTENER_SET_ORIENTATION_QUATERNION },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LISTENER_ID, listenerID },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_QUATERNION, { orientation.w, orientation.x, orientation.y, orientation.z } }
			};

			ExecuteCommand(j.dump());
		}

		void SetListenerTransform(const std::string & listenerID, const Common::CTransform & transform) {
			
			const auto position = transform.GetPosition();
			const auto orientation = transform.GetOrientation();

			json j = {
				{ BRTConnectivity::CCommand::FIELD_CONTENT_COMMAND,
					BRTConnectivity::CCommandList::COMMAND_LISTENER_SET_TRANSFORM },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LISTENER_ID, listenerID },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_LOCATION, { position.x, position.y, position.z } },
				{ BRTConnectivity::CCommand::FIELD_CONTENT_ORIENTATION_QUATERNION, { orientation.w, orientation.x, orientation.y, orientation.z } }
			};

			ExecuteCommand(j.dump());
		}

	
		///////////////////////////
		// PROCESS METHODs
		//////////////////////////

		/**
		 * @brief Start audio processing
		*/		
		void ProcessAll() {
			// Prevent entry from callbacks belonging to an active operation.
			if (IsProcessingOnCurrentThread() || IsDispatchingCommandsOnCurrentThread()) {
				SET_RESULT(	RESULT_ERROR_NOTALLOWED, "ProcessAll cannot be called from an active manager operation.");
				return;
			}

			std::lock_guard<std::mutex> lock(mutex);

			if (setupModeActivated) {
				return;
			}

			// Temporary restriction while multi-thread processing is reviewed.
			if (multiThreadingEnabled) {
				SET_RESULT(RESULT_ERROR_NOTALLOWED, "Multi-thread processing is not supported by this context yet.");
				return;
			}

			try {
				CProcessingContext processingContext(this);
				ProcessMonoThread();
			} catch (...) {
				// Discard commands generated by an interrupted rendering operation.
				pendingCommands.clear();
				throw;
			}

			// The processing context has ended, and sample callbacks have returned.
			// The manager mutex is still held.
			DrainPendingCommands();
		}
		
		/////////////////////////////////////////////
		// Execute Configuration / Setups METHODs
		/////////////////////////////////////////////

		/**
		 * @brief Execute a configuration update operation. If the current thread is processing audio, 
		 * the operation is not executed and an error is returned. If the current thread is dispatching commands,
		 * the operation is executed immediately. Otherwise, the manager mutex is acquired and the operation is executed.
		 * Any commands generated during the operation are appended to the pending commands list and dispatched after
		 * the operation completes.
		 * @tparam Operation 
		 * @param operation 
		 * @return 
		 */
		template <typename Operation>
		bool ExecuteConfigurationUpdate(Operation operation) {
			if (IsProcessingOnCurrentThread()) {
				SET_RESULT(RESULT_ERROR_NOTALLOWED, "Configuration cannot be changed during audio processing. "
													"Use an implemented command to defer the change.");
				return false;
			}

			// The thread already holds the manager’s mutex.
			if (IsDispatchingCommandsOnCurrentThread()) {
				return operation();
			}

			std::lock_guard<std::mutex> lock(mutex);

			bool result = false;

			try {
				// Commands generated within are appended.
				CCommandDispatchContext controlContext(this);
				result = operation();
			} catch (...) {
				pendingCommands.clear();
				throw;
			}

			DrainPendingCommands();
			return result;
		}		

		/**
		 * @brief Submit a command.
		 *
		 * External calls acquire the manager mutex and dispatch all pending
		 * commands before returning.
		 *
		 * Calls made during audio processing or command dispatch only enqueue
		 * the command. The enclosing operation dispatches it later.
		 */
		void ExecuteCommand(const std::string & commandJson) {
			// Parsing only touches this local object.
			BRTConnectivity::CCommand command(commandJson);
			
			if (IsProcessingOnCurrentThread() || IsDispatchingCommandsOnCurrentThread()) {

				if (setupModeActivated) {
					SET_RESULT(RESULT_ERROR_NOTALLOWED, "Commands cannot be dispatched during setup.");
					return;
				}

				pendingCommands.push_back(std::move(command));
				return;
			}

			std::lock_guard<std::mutex> lock(mutex);

			if (setupModeActivated) {
				SET_RESULT(RESULT_ERROR_NOTALLOWED,	"Commands cannot be dispatched during setup.");
				return;
			}

			pendingCommands.push_back(std::move(command));
			DrainPendingCommands();
		}

		template <typename Operation>
		bool ExecuteSetupUpdate(Operation operation) {
			return ExecuteConfigurationUpdate(
				[this, &operation]() {
					if (commandBroadcastActive) {
						SET_RESULT(RESULT_ERROR_NOTALLOWED,
							"Connections cannot be rebuilt during a command broadcast.");
						return false;
					}

					struct CSetupScope {
						bool & flag;
						bool previous;

						explicit CSetupScope(bool & setupFlag)
							: flag(setupFlag)
							, previous(setupFlag) {
							flag = true;
						}

						~CSetupScope() noexcept {
							flag = previous;
						}

						CSetupScope(const CSetupScope &) = delete;
						CSetupScope & operator=(const CSetupScope &) = delete;
					};

					CSetupScope setupScope(setupModeActivated);
					return operation();
				});
		}

	private:
		/////////////////
		// Methods
		/////////////////

		/**
		 * @brief Start processing on each of the sources.
		*/
		void ProcessMonoThread() {
			for (auto it = audioSources.begin(); it != audioSources.end(); it++) {
				if (!(*it)->IsVirtualSource()) {
					(*it)->PropagateSamples();
				}
			}
			for (auto it = soundFields.begin(); it != soundFields.end(); it++) {				
				(*it)->PropagateSamples();				
			}
			for (auto it = listenerModels.begin(); it != listenerModels.end(); it++)
				(*it)->ProcessModelWithoutInputsSamples();
		}
			
		void ProcessVirtualSourceInternal(const std::string & _sourceID) {
			if (!IsProcessingOnCurrentThread()) {
				SET_RESULT(RESULT_ERROR_NOTALLOWED,	"Virtual sources can only be processed inside an active block.");
				return;
			}

			auto it = std::find_if(	audioSources.begin(), audioSources.end(),
				[&_sourceID](
					const std::shared_ptr<BRTSourceModel::CSourceModelBase> & source) {
					return source->GetID() == _sourceID;
				});

			if (it == audioSources.end()) {
				SET_RESULT(RESULT_ERROR_INVALID_PARAM, "There is no source with that ID.");
				return;
			}

			if (!(*it)->IsVirtualSource()) {
				SET_RESULT(RESULT_ERROR_NOTALLOWED, "This operation only processes virtual sources.");
				return;
			}

			(*it)->PropagateSamples();
		}

		/**
		 * @brief Start processing on each of the sources.
		 * EXPERIMENTAL: It uses multithreading to process each source and listener in parallel. It is not recommended to use this method, as it may cause problems with some modules that are not thread-safe.
		*/
		void ProcessMultiThread() {						
			std::vector<std::thread> threads;
			
			for (auto it = audioSources.begin(); it != audioSources.end(); it++) {				
				threads.push_back(std::move(std::thread(&BRTSourceModel::CSourceModelBase::PropagateSamples, *it)));				
			}
			for (auto it = listenerModels.begin(); it != listenerModels.end(); it++) {
				threads.push_back(std::move(std::thread(&BRTListenerModel::CListenerModelBase::ProcessModelWithoutInputsSamples, *it)));
			}
			for (auto & thread_i : threads) {
				thread_i.join();
			}
		}

		/**
		 * @brief Find model in a shared_ptr list
		 * @tparam T base type
		 * @param _list list of shared_ptr of T objects
		 * @param _ID ID to find
		 * @return pointer to the model if found, otherwise nullptr
		 */
		template <typename T>
		std::shared_ptr<T> FindModel(std::vector<std::shared_ptr<T>> _list, const std::string & _ID) {
			auto it = std::find_if(_list.begin(), _list.end(), [&_ID](std::shared_ptr<T> & item) { return item->GetModelID() == _ID; });
			if (it != _list.end()) {
				return *it;
			}
			return nullptr;
		}

		/**
		 * @brief Find sound source by ID
		 * @param _ID sound source ID
		 * @return Sound source pointer if found, otherwise nullptr
		 */
		std::shared_ptr<BRTSourceModel::CSourceModelBase> FindSoundSource(const std::string & _ID) {
			auto it = std::find_if(audioSources.begin(), audioSources.end(), [&_ID](std::shared_ptr<BRTSourceModel::CSourceModelBase> & sourceItem) { return sourceItem->GetID() == _ID; });
			if (it != audioSources.end()) {
				return *it;
			}
			return nullptr;
		}

		/**
		 * @brief Checks if the current thread is processing audio. 
		 * It does so by checking if the current processing context is associated with this manager.
		 * @return true if the current thread is processing audio, otherwise false
		 */
		bool IsProcessingOnCurrentThread() const {
			for (auto * context = CProcessingContext::Current();
				context != nullptr;
				context = context->previous) {
				if (context->manager == this) {
					return true;
				}
			}

			return false;
		}

		/**
		 * @brief Checks if the current thread is dispatching commands. 
		 * It does so by checking if the current command dispatch context is associated with this manager.
		 * @return true if the current thread is dispatching commands, otherwise false
		 */
		bool IsDispatchingCommandsOnCurrentThread() const {
			for (auto * context = CCommandDispatchContext::Current();
				context != nullptr;
				context = context->previous) {
				if (context->manager == this) {
					return true;
				}
			}

			return false;
		}

		// Commands Queue
		/**
		 * @brief Dispatch queued commands in FIFO order.
		 *
		 * Preconditions:
		 * - The current thread holds the manager mutex.
		 * - Audio processing callbacks have returned.
		 * - No command dispatch is already active for this manager
		 *   on the current thread.
		 */
		void DrainPendingCommands() {
			if (pendingCommands.empty()) {
				return;
			}

			CCommandDispatchContext dispatchContext(this);

			try {
				while (!pendingCommands.empty()) {
					BRTConnectivity::CCommand command = std::move(pendingCommands.front());
					pendingCommands.pop_front();
					// Complete this broadcast before dispatching the next command.
					commandBroadcastActive = true;
					commandsExitPoint->sendData(command);
					commandBroadcastActive = false;
				}
			} catch (...) {
				// Do not retain commands derived from an interrupted operation.
				commandBroadcastActive = false;
				pendingCommands.clear();
				throw;
			}
		}

		/**
		 * @brief Executes a resource update operation safely. Resource replacement cannot run inside sample-processing callbacks.
		 * @tparam Operation The type of the operation to execute.
		 * @param operation The operation to execute.
		 * @return true if the operation was successful, false otherwise.
		 */
		template <typename Operation>
		bool ExecuteResourceUpdate(Operation operation) {
			return ExecuteConfigurationUpdate(
				[this, &operation]() {
					if (setupModeActivated) {
						SET_RESULT(RESULT_ERROR_NOTALLOWED, "Resources must be assigned after EndSetup.");
						return false;
					}

					return operation();
				});
		}		

		///////////////
		// Attributes
		///////////////
		std::shared_ptr<BRTConnectivity::CExitPointCommand> commandsExitPoint; // Exit point to emit control commands
						
		std::deque<BRTConnectivity::CCommand> pendingCommands;

		std::vector<std::shared_ptr<BRTSourceModel::CSourceModelBase>> audioSources; // List of audio sources
		std::vector<std::shared_ptr<BRTSoundFields::CSoundFieldModelBase>> soundFields; // List of sound fields
		std::vector<std::shared_ptr<CListenerBase>> listeners; // List of listeners
		std::vector<std::shared_ptr<BRTListenerModel::CListenerModelBase>> listenerModels; // List of listener Models
		std::vector<std::shared_ptr<BRTEnvironmentModel::CEnviromentModelBase>> environmentModels; // List of virtual sources environments
		std::vector<std::shared_ptr<BRTBilateralFilter::CBilateralFilterModelBase>> bilateralFilters; // List of binaural filters

		bool initialized;
		bool setupModeActivated;
		bool multiThreadingEnabled;
		bool commandBroadcastActive;

		mutable std::mutex mutex;
		
		friend class CListener;
		friend class BRTListenerModel::CListenerDirectHRTFConvolutionModel;
		friend class BRTListenerModel::CListenerDirectBRIRConvolutionModel;
		friend class BRTListenerModel::CListenerAmbisonicVirtualLoudspeakersModel;
		friend class BRTListenerModel::CListenerAmbisonicReverberantVirtualLoudspeakersModel;
		friend class BRTEnvironmentModel::CVirtualSourceManager;
	};
}
#endif
libtomcrypt = {}

function libtomcrypt:include(includes)
	if includes:handle(self:name()) then
		defines{
			"LTM_DESC"
		}

		includedirs {
			path.join(ThirdPartyFolder(), "libtomcrypt/src/headers")
		}
	end
end

function libtomcrypt:link(links)
	links:add(self:name())
	links:linkto(libtommath)
end

function libtomcrypt:use()
	
end

function libtomcrypt:name()
	return "libtomcrypt"
end

function libtomcrypt:project()
	local folder = ThirdPartyFolder()
	local includes = Includes:create()

	project(self:name())
        targetdir(TargetDirectoryLib)
		location "%{wks.location}/thirdparty/%{prj.name}"
		kind "StaticLib"
		language "C"
		
		-- Only the sources OpenAssetTools needs (md5, sha1, sha256, sha512, base64, RSA PKCS#1 verify via the LibTomMath descriptor)
		-- plus their transitive dependencies. Everything else in libtomcrypt is intentionally not compiled.
		local sources = {
			"hashes/md5.c",
			"hashes/sha1.c",
			"hashes/sha1_desc.c",
			"hashes/sha1_x86.c",
			"hashes/sha2/sha256.c",
			"hashes/sha2/sha256_desc.c",
			"hashes/sha2/sha256_x86.c",
			"hashes/sha2/sha512.c",
			"hashes/sha2/sha512_desc.c",
			"hashes/sha2/sha512_x86.c",
			"hashes/sha3.c",
			"hashes/sha3_test.c",
			"math/ltm_desc.c",
			"math/multi.c",
			"math/rand_prime.c",
			"misc/base64/base64_decode.c",
			"misc/base64/base64_encode.c",
			"misc/crypt/crypt_argchk.c",
			"misc/crypt/crypt_find_hash.c",
			"misc/crypt/crypt_find_hash_oid.c",
			"misc/crypt/crypt_hash_descriptor.c",
			"misc/crypt/crypt_hash_is_valid.c",
			"misc/crypt/crypt_ltc_mp_descriptor.c",
			"misc/crypt/crypt_prng_descriptor.c",
			"misc/crypt/crypt_prng_is_valid.c",
			"misc/crypt/crypt_register_hash.c",
			"misc/mem_neq.c",
			"misc/zeromem.c",
			"pk/asn1/der/bit/der_decode_bit_string.c",
			"pk/asn1/der/bit/der_decode_raw_bit_string.c",
			"pk/asn1/der/bit/der_length_bit_string.c",
			"pk/asn1/der/boolean/der_decode_boolean.c",
			"pk/asn1/der/boolean/der_length_boolean.c",
			"pk/asn1/der/choice/der_decode_choice.c",
			"pk/asn1/der/custom_type/der_decode_custom_type.c",
			"pk/asn1/der/custom_type/der_length_custom_type.c",
			"pk/asn1/der/general/der_asn1_maps.c",
			"pk/asn1/der/general/der_decode_asn1_identifier.c",
			"pk/asn1/der/general/der_decode_asn1_length.c",
			"pk/asn1/der/general/der_encode_asn1_identifier.c",
			"pk/asn1/der/general/der_encode_asn1_length.c",
			"pk/asn1/der/general/der_length_asn1_identifier.c",
			"pk/asn1/der/general/der_length_asn1_length.c",
			"pk/asn1/der/generalizedtime/der_decode_generalizedtime.c",
			"pk/asn1/der/generalizedtime/der_length_generalizedtime.c",
			"pk/asn1/der/ia5/der_decode_ia5_string.c",
			"pk/asn1/der/ia5/der_length_ia5_string.c",
			"pk/asn1/der/integer/der_decode_integer.c",
			"pk/asn1/der/integer/der_length_integer.c",
			"pk/asn1/der/object_identifier/der_decode_object_identifier.c",
			"pk/asn1/der/object_identifier/der_length_object_identifier.c",
			"pk/asn1/der/octet/der_decode_octet_string.c",
			"pk/asn1/der/octet/der_length_octet_string.c",
			"pk/asn1/der/printable_string/der_decode_printable_string.c",
			"pk/asn1/der/printable_string/der_length_printable_string.c",
			"pk/asn1/der/sequence/der_decode_sequence_ex.c",
			"pk/asn1/der/sequence/der_decode_sequence_flexi.c",
			"pk/asn1/der/sequence/der_decode_sequence_multi.c",
			"pk/asn1/der/sequence/der_length_sequence.c",
			"pk/asn1/der/sequence/der_sequence_free.c",
			"pk/asn1/der/short_integer/der_decode_short_integer.c",
			"pk/asn1/der/short_integer/der_length_short_integer.c",
			"pk/asn1/der/teletex_string/der_decode_teletex_string.c",
			"pk/asn1/der/teletex_string/der_length_teletex_string.c",
			"pk/asn1/der/utctime/der_decode_utctime.c",
			"pk/asn1/der/utctime/der_length_utctime.c",
			"pk/asn1/der/utf8/der_decode_utf8_string.c",
			"pk/asn1/der/utf8/der_length_utf8_string.c",
			"pk/asn1/oid/pk_get.c",
			"pk/asn1/oid/pk_oid_cmp.c",
			"pk/asn1/oid/pk_oid_str.c",
			"pk/asn1/x509/x509_decode_public_key_from_certificate.c",
			"pk/asn1/x509/x509_decode_spki.c",
			"pk/asn1/x509/x509_decode_subject_public_key_info.c",
			"pk/ecc/ltc_ecc_is_point_at_infinity.c",
			"pk/ecc/ltc_ecc_map.c",
			"pk/ecc/ltc_ecc_mul2add.c",
			"pk/ecc/ltc_ecc_mulmod_timing.c",
			"pk/ecc/ltc_ecc_points.c",
			"pk/ecc/ltc_ecc_projective_add_point.c",
			"pk/ecc/ltc_ecc_projective_dbl_point.c",
			"pk/pkcs1/pkcs_1_mgf1.c",
			"pk/pkcs1/pkcs_1_pss_decode.c",
			"pk/pkcs1/pkcs_1_v1_5_decode.c",
			"pk/rsa/rsa_exptmod.c",
			"pk/rsa/rsa_import.c",
			"pk/rsa/rsa_import_x509.c",
			"pk/rsa/rsa_key.c",
			"pk/rsa/rsa_make_key.c",
			"pk/rsa/rsa_verify_hash.c",
		}

		files {
			path.join(folder, "libtomcrypt/src/**.h")
		}
		for _, source in ipairs(sources) do
			files { path.join(folder, "libtomcrypt/src", source) }
		end
		
		defines {
			"_CRT_SECURE_NO_WARNINGS",
			"_CRT_NONSTDC_NO_DEPRECATE",
			"LTC_SOURCE",
			"LTC_NO_TEST",
			"LTC_NO_PROTOTYPES"
		}
		
		self:include(includes)
		libtommath:include(includes)

		-- Disable warnings. They do not have any value to us since it is not our code.
		warnings "off"
end

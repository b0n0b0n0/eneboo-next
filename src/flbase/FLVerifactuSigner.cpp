/***************************************************************************
                           FLVerifactuSigner.cpp
                         -------------------
begin                : mie nov 05 2026
copyright            : (C) 2026 by InfoSiAL, S.L.
email                : mail@infosial.com
***************************************************************************/
/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; version 2 of the License.               *
 ***************************************************************************/
/***************************************************************************
   Este  programa es software libre. Puede redistribuirlo y/o modificarlo
   bajo  los  terminos  de  la  Licencia  Publica General de GNU   en  su
   version 2, publicada  por  la  Free  Software Foundation.
 ***************************************************************************/

#include "FLVerifactuSigner.h"

#include <libxml/parser.h>
#include <libxml/tree.h>

#include <xmlsec/xmlsec.h>
#include <xmlsec/xmltree.h>
#include <xmlsec/xmldsig.h>
#include <xmlsec/templates.h>
#include <xmlsec/crypto.h>
#include <xmlsec/app.h>
#include <xmlsec/strings.h>
#include <xmlsec/openssl/x509.h>

#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/rand.h>

bool FLVerifactuSigner::initialized_ = false;
void *FLVerifactuSigner::key_ = 0;

// Politica de firma fija de la AGE que exige el documento oficial VERI*FACTU
// de especificacion de la firma (apartado 4, "Formato de firma electronica").
// No son valores a calcular: son los publicados por la propia AGE para esa
// politica (https://sede.administracion.gob.es/politica_de_firma_anexo_1.pdf).
static const char *const XADES_NS = "http://uri.etsi.org/01903/v1.3.2#";
static const char *const XADES141_NS = "http://uri.etsi.org/01903/v1.4.1#";
static const char *const DS_NS = "http://www.w3.org/2000/09/xmldsig#";
static const char *const POLICY_OID = "urn:oid:2.16.724.1.3.1.1.2.1.9";
static const char *const POLICY_URL = "https://sede.administracion.gob.es/politica_de_firma_anexo_1.pdf";
static const char *const POLICY_HASH_SHA1_B64 = "G7roucf600+f03r/o0bAOQ6WAs0=";
static const char *const SHA1_URI = "http://www.w3.org/2000/09/xmldsig#sha1";
static const char *const XML_MIMETYPE_OID = "urn:oid:1.2.840.10003.5.109.10";

static QString b64(const unsigned char *data, int len)
{
  QCString out(len * 2 + 16); // EVP_EncodeBlock's worst case, with margin
  int outLen = EVP_EncodeBlock(reinterpret_cast<unsigned char *>(out.data()),
                                data, len);
  out.truncate(outLen);
  return QString::fromLatin1(out);
}

static QString randomId(const QString &prefix)
{
  unsigned char raw[16];
  RAND_bytes(raw, sizeof(raw));
  QString hex;
  for (int i = 0; i < 16; ++i) {
    QString byteHex;
    byteHex.sprintf("%02x", raw[i]);
    hex += byteHex;
  }
  // Formato tipo UUID (8-4-4-4-12), con el prefijo "xmlsig-" para que el
  // conjunto sea un NCName valido (un ID XML no puede empezar por un digito).
  QString uuid = hex.mid(0, 8) + QString::fromLatin1("-") + hex.mid(8, 4) +
                 QString::fromLatin1("-") + hex.mid(12, 4) + QString::fromLatin1("-") +
                 hex.mid(16, 4) + QString::fromLatin1("-") + hex.mid(20, 12);
  return prefix + uuid;
}

static QString certDigestSha1B64(X509 *cert)
{
  unsigned char md[EVP_MAX_MD_SIZE];
  unsigned int mdLen = 0;
  X509_digest(cert, EVP_sha1(), md, &mdLen);
  return b64(md, static_cast<int>(mdLen));
}

static QString certIssuerName(X509 *cert)
{
  BIO *bio = BIO_new(BIO_s_mem());
  X509_NAME_print_ex(bio, X509_get_issuer_name(cert), 0, XN_FLAG_RFC2253);
  char *data = 0;
  long len = BIO_get_mem_data(bio, &data);
  QString s = QString::fromUtf8(data, static_cast<int>(len));
  BIO_free(bio);
  return s;
}

static QString certSerialDecimal(X509 *cert)
{
  ASN1_INTEGER *serial = X509_get_serialNumber(cert);
  BIGNUM *bn = ASN1_INTEGER_to_BN(serial, 0);
  char *dec = BN_bn2dec(bn);
  QString s = QString::fromLatin1(dec);
  OPENSSL_free(dec);
  BN_free(bn);
  return s;
}

// <ds:DigestMethod Algorithm="..."/><ds:DigestValue>...</ds:DigestValue>,
// construido a mano (no via plantillas de xmlsec1, que son para las
// referencias que xmlsec1 calcula/verifica; estas son metadatos informativos
// de XAdES, con valores ya conocidos/fijos).
static void addDigestNode(xmlNodePtr parent, xmlNsPtr dsNs, const char *algorithmUri,
                           const QString &digestValueB64)
{
  xmlNodePtr dm = xmlNewChild(parent, dsNs, reinterpret_cast<const xmlChar *>("DigestMethod"), 0);
  xmlNewProp(dm, reinterpret_cast<const xmlChar *>("Algorithm"),
             reinterpret_cast<const xmlChar *>(algorithmUri));
  QCString dvUtf8(digestValueB64.utf8());
  xmlNewChild(parent, dsNs, reinterpret_cast<const xmlChar *>("DigestValue"),
              reinterpret_cast<const xmlChar *>(dvUtf8.data()));
}

bool FLVerifactuSigner::init(QString &error)
{
  if (initialized_)
    return true;

  xmlInitParser();

  if (xmlSecInit() < 0) {
    error = QString::fromLatin1("xmlSecInit() ha fallado");
    return false;
  }
  if (xmlSecCryptoAppInit(0) < 0) {
    error = QString::fromLatin1("xmlSecCryptoAppInit() ha fallado");
    return false;
  }
  if (xmlSecCryptoInit() < 0) {
    error = QString::fromLatin1("xmlSecCryptoInit() ha fallado");
    return false;
  }

  initialized_ = true;
  return true;
}

void FLVerifactuSigner::shutdown()
{
  if (!initialized_)
    return;

  if (key_) {
    xmlSecKeyDestroy(static_cast<xmlSecKeyPtr>(key_));
    key_ = 0;
  }

  xmlSecCryptoShutdown();
  xmlSecCryptoAppShutdown();
  xmlSecShutdown();
  xmlCleanupParser();

  initialized_ = false;
}

bool FLVerifactuSigner::cargarCertificado(const QString &pfxPath, const QString &pfxPassword,
                                           QString &error)
{
  if (!initialized_ && !init(error))
    return false;

  QCString pathUtf8(pfxPath.utf8());
  QCString pwdUtf8(pfxPassword.utf8());

  xmlSecKeyPtr newKey = xmlSecCryptoAppPkcs12Load(pathUtf8.data(), pwdUtf8.data(), 0, 0);
  if (newKey == 0) {
    error = QString::fromLatin1("No se ha podido cargar el certificado PKCS#12: ") + pfxPath;
    return false;
  }

  if (key_)
    xmlSecKeyDestroy(static_cast<xmlSecKeyPtr>(key_));
  key_ = newKey;
  return true;
}

QString FLVerifactuSigner::firmarRegistro(const QString &xmlRegistro, const QString &fechaHoraFirma,
                                           QString &error)
{
  if (!initialized_ && !init(error))
    return QString::null;
  if (!key_) {
    error = QString::fromLatin1("No hay ningun certificado cargado (llama antes a cargarCertificado())");
    return QString::null;
  }

  QCString xmlUtf8(xmlRegistro.utf8());
  xmlDocPtr doc = xmlReadMemory(xmlUtf8.data(), xmlUtf8.length(), "registro.xml", 0, 0);
  if (doc == 0) {
    error = QString::fromLatin1("El XML del registro no se ha podido parsear");
    return QString::null;
  }

  xmlNodePtr rootNode = xmlDocGetRootElement(doc);
  if (rootNode == 0) {
    xmlFreeDoc(doc);
    error = QString::fromLatin1("El XML del registro no tiene elemento raiz");
    return QString::null;
  }

  QString sigId = randomId(QString::fromLatin1("xmlsig-"));
  QString ref0Id = sigId + QString::fromLatin1("-ref0");
  QString signedPropsId = sigId + QString::fromLatin1("-signedprops");
  QString sigValueId = sigId + QString::fromLatin1("-sigvalue");

  QCString sigIdUtf8(sigId.utf8());
  // ...NsPref (not the plain xmlSecTmplSignatureCreate) so the signature
  // namespace is declared with the "ds" prefix, matching the official
  // example exactly, instead of xmlsec1's own default of making it the
  // unprefixed default namespace (semantically equivalent, but no reason
  // not to match the reference example when a one-argument swap gets it).
  xmlNodePtr signNode = xmlSecTmplSignatureCreateNsPref(
      doc, xmlSecTransformInclC14NId, xmlSecTransformRsaSha256Id,
      reinterpret_cast<const xmlChar *>(sigIdUtf8.data()),
      reinterpret_cast<const xmlChar *>("ds"));
  if (signNode == 0) {
    xmlFreeDoc(doc);
    error = QString::fromLatin1("xmlSecTmplSignatureCreate() ha fallado");
    return QString::null;
  }
  // Firma "enveloped": el <ds:Signature> es el ultimo hijo del propio
  // registro que firma (apartado 6 "Datos de salida" del documento oficial:
  // RegistroAlta/Signature, RegistroAnulacion/Signature o Evento/Signature).
  xmlAddChild(rootNode, signNode);

  // Referencia 1: el documento entero (URI=""), con la transformacion
  // "enveloped-signature" para excluir el propio nodo Signature de su huella.
  QCString ref0IdUtf8(ref0Id.utf8());
  xmlNodePtr refNode1 = xmlSecTmplSignatureAddReference(
      signNode, xmlSecTransformSha256Id,
      reinterpret_cast<const xmlChar *>(ref0IdUtf8.data()),
      reinterpret_cast<const xmlChar *>(""), 0);
  xmlSecTmplReferenceAddTransform(refNode1, xmlSecTransformEnvelopedId);

  // Referencia 2: las xades:SignedProperties (requisito XAdES-EPES).
  QString signedPropsUri = QString::fromLatin1("#") + signedPropsId;
  QCString signedPropsUriUtf8(signedPropsUri.utf8());
  xmlNodePtr refNode2 = xmlSecTmplSignatureAddReference(
      signNode, xmlSecTransformSha256Id, 0,
      reinterpret_cast<const xmlChar *>(signedPropsUriUtf8.data()),
      reinterpret_cast<const xmlChar *>("http://uri.etsi.org/01903#SignedProperties"));
  xmlSecTmplReferenceAddTransform(refNode2, xmlSecTransformInclC14NId);

  // KeyInfo: certificado X.509 (ya contiene la clave publica, asi que basta
  // con el). NOTA: el ejemplo oficial incluye ademas un <ds:KeyValue> con el
  // RSAKeyValue explicito (modulo+exponente) como informacion redundante;
  // xmlSecTmplKeyInfoAddKeyValue() crea el nodo pero xmlsec1 no lo rellena
  // automaticamente a partir de una clave cargada via PKCS#12 en esta
  // version, y un <ds:KeyValue/> vacio no es valido contra el esquema de
  // XML-DSig (su tipo exige un hijo RSAKeyValue/DSAKeyValue/...) - omitirlo
  // es mas seguro que dejar un elemento vacio sin contenido.
  xmlNodePtr keyInfoNode = xmlSecTmplSignatureEnsureKeyInfo(signNode, 0);
  xmlSecTmplKeyInfoAddX509Data(keyInfoNode);

  // ds: ya quedo declarado por xmlSecTmplSignatureCreate() en el propio
  // signNode (<ds:Signature xmlns:ds="...">) - reutilizamos ese mismo
  // puntero de namespace (no uno nuevo y "huerfano") para que los nodos
  // ds:* que construimos a mano hereden la declaracion ya existente en vez
  // de requerir una redeclaracion que nunca se emitiria al serializar.
  xmlNsPtr dsNs = signNode->ns;

  // Id de la SignatureValue (solo informativo/no verificado por xmlsec1, pero
  // presente en el ejemplo oficial).
  xmlNodePtr sigValueNode = xmlSecFindChild(signNode, xmlSecNodeSignatureValue, xmlSecDSigNs);
  if (sigValueNode) {
    QCString sigValueIdUtf8(sigValueId.utf8());
    xmlSetProp(sigValueNode, reinterpret_cast<const xmlChar *>("Id"),
               reinterpret_cast<const xmlChar *>(sigValueIdUtf8.data()));
  }

  // ds:Object > xades:QualifyingProperties > xades:SignedProperties, con la
  // estructura exacta del ejemplo oficial (apartado 8.2).
  xmlNodePtr objectNode = xmlSecTmplSignatureAddObject(signNode, 0, 0, 0);

  // xades/xades141 son namespaces nuevos aqui: hay que declararlos
  // colgando de un nodo real (qualProps) para que libxml2 emita su
  // "xmlns:xades=..." al serializar - un xmlNewNs(0, ...) sin nodo
  // propietario crea un namespace "fantasma" que los elementos pueden
  // referenciar en memoria (y que xmlsec1 puede canonicalizar bien porque
  // trabaja sobre el arbol vivo) pero que nunca llega a declararse en el
  // XML serializado, dejando el documento mal formado en cuanto a
  // namespaces (y por tanto invalido para cualquier parser que no sea tan
  // permisivo como el de esta misma libxml2 al reabrirlo).
  xmlNodePtr qualProps = xmlNewChild(objectNode, 0,
                                      reinterpret_cast<const xmlChar *>("QualifyingProperties"), 0);
  xmlNsPtr xadesNs = xmlNewNs(qualProps, reinterpret_cast<const xmlChar *>(XADES_NS),
                              reinterpret_cast<const xmlChar *>("xades"));
  xmlNewNs(qualProps, reinterpret_cast<const xmlChar *>(XADES141_NS),
           reinterpret_cast<const xmlChar *>("xades141"));
  xmlSetNs(qualProps, xadesNs);
  QString target = QString::fromLatin1("#") + sigId;
  QCString targetUtf8(target.utf8());
  xmlNewProp(qualProps, reinterpret_cast<const xmlChar *>("Target"),
             reinterpret_cast<const xmlChar *>(targetUtf8.data()));

  xmlNodePtr signedProps = xmlNewChild(qualProps, xadesNs,
                                        reinterpret_cast<const xmlChar *>("SignedProperties"), 0);
  QCString signedPropsIdUtf8(signedPropsId.utf8());
  xmlNewProp(signedProps, reinterpret_cast<const xmlChar *>("Id"),
             reinterpret_cast<const xmlChar *>(signedPropsIdUtf8.data()));

  xmlNodePtr signedSigProps = xmlNewChild(
      signedProps, xadesNs, reinterpret_cast<const xmlChar *>("SignedSignatureProperties"), 0);

  QCString signingTimeUtf8(fechaHoraFirma.utf8());
  xmlNewChild(signedSigProps, xadesNs, reinterpret_cast<const xmlChar *>("SigningTime"),
              reinterpret_cast<const xmlChar *>(signingTimeUtf8.data()));

  // SigningCertificate: un xades:Cert por cada certificado de la cadena
  // (hoja + CAs intermedias) presente en el PKCS#12 cargado.
  xmlNodePtr signingCert = xmlNewChild(signedSigProps, xadesNs,
                                        reinterpret_cast<const xmlChar *>("SigningCertificate"), 0);

  xmlSecKeyDataPtr x509Data = xmlSecKeyGetData(static_cast<xmlSecKeyPtr>(key_), xmlSecOpenSSLKeyDataX509Id);
  xmlSecSize numCerts = x509Data ? xmlSecOpenSSLKeyDataX509GetCertsSize(x509Data) : 0;
  for (xmlSecSize i = 0; i < numCerts; ++i) {
    X509 *cert = xmlSecOpenSSLKeyDataX509GetCert(x509Data, i);
    if (!cert)
      continue;

    xmlNodePtr certNode = xmlNewChild(signingCert, xadesNs, reinterpret_cast<const xmlChar *>("Cert"), 0);

    xmlNodePtr certDigest = xmlNewChild(certNode, xadesNs,
                                         reinterpret_cast<const xmlChar *>("CertDigest"), 0);
    addDigestNode(certDigest, dsNs, SHA1_URI, certDigestSha1B64(cert));

    xmlNodePtr issuerSerial = xmlNewChild(certNode, xadesNs,
                                           reinterpret_cast<const xmlChar *>("IssuerSerial"), 0);
    QCString issuerUtf8(certIssuerName(cert).utf8());
    xmlNewChild(issuerSerial, dsNs, reinterpret_cast<const xmlChar *>("X509IssuerName"),
                reinterpret_cast<const xmlChar *>(issuerUtf8.data()));
    QCString serialUtf8(certSerialDecimal(cert).utf8());
    xmlNewChild(issuerSerial, dsNs, reinterpret_cast<const xmlChar *>("X509SerialNumber"),
                reinterpret_cast<const xmlChar *>(serialUtf8.data()));
  }

  // SignaturePolicyIdentifier: politica fija de la AGE exigida por VeriFactu
  // (ver constantes al principio de este fichero).
  xmlNodePtr sigPolicyId = xmlNewChild(signedSigProps, xadesNs,
                                        reinterpret_cast<const xmlChar *>("SignaturePolicyIdentifier"), 0);
  xmlNodePtr sigPolicyIdNode = xmlNewChild(sigPolicyId, xadesNs,
                                            reinterpret_cast<const xmlChar *>("SignaturePolicyId"), 0);
  xmlNodePtr sigPolicyIdInner = xmlNewChild(sigPolicyIdNode, xadesNs,
                                             reinterpret_cast<const xmlChar *>("SigPolicyId"), 0);
  xmlNewChild(sigPolicyIdInner, xadesNs, reinterpret_cast<const xmlChar *>("Identifier"),
              reinterpret_cast<const xmlChar *>(POLICY_OID));
  xmlNewChild(sigPolicyIdInner, xadesNs, reinterpret_cast<const xmlChar *>("Description"), 0);

  xmlNodePtr sigPolicyHash = xmlNewChild(sigPolicyIdNode, xadesNs,
                                          reinterpret_cast<const xmlChar *>("SigPolicyHash"), 0);
  addDigestNode(sigPolicyHash, dsNs, SHA1_URI, QString::fromLatin1(POLICY_HASH_SHA1_B64));

  xmlNodePtr sigPolicyQualifiers = xmlNewChild(
      sigPolicyIdNode, xadesNs, reinterpret_cast<const xmlChar *>("SigPolicyQualifiers"), 0);
  xmlNodePtr sigPolicyQualifier = xmlNewChild(
      sigPolicyQualifiers, xadesNs, reinterpret_cast<const xmlChar *>("SigPolicyQualifier"), 0);
  xmlNewChild(sigPolicyQualifier, xadesNs, reinterpret_cast<const xmlChar *>("SPURI"),
              reinterpret_cast<const xmlChar *>(POLICY_URL));

  // SignedDataObjectProperties/DataObjectFormat: referencia a ref0, texto XML
  // UTF-8.
  xmlNodePtr signedDataObjProps = xmlNewChild(
      signedProps, xadesNs, reinterpret_cast<const xmlChar *>("SignedDataObjectProperties"), 0);
  xmlNodePtr dataObjFormat = xmlNewChild(
      signedDataObjProps, xadesNs, reinterpret_cast<const xmlChar *>("DataObjectFormat"), 0);
  QString objRef = QString::fromLatin1("#") + ref0Id;
  QCString objRefUtf8(objRef.utf8());
  xmlNewProp(dataObjFormat, reinterpret_cast<const xmlChar *>("ObjectReference"),
             reinterpret_cast<const xmlChar *>(objRefUtf8.data()));
  xmlNodePtr objIdentifier = xmlNewChild(
      dataObjFormat, xadesNs, reinterpret_cast<const xmlChar *>("ObjectIdentifier"), 0);
  xmlNewChild(objIdentifier, xadesNs, reinterpret_cast<const xmlChar *>("Identifier"),
              reinterpret_cast<const xmlChar *>(XML_MIMETYPE_OID));
  xmlNewChild(objIdentifier, xadesNs, reinterpret_cast<const xmlChar *>("Description"), 0);
  xmlNewChild(dataObjFormat, xadesNs, reinterpret_cast<const xmlChar *>("MimeType"),
              reinterpret_cast<const xmlChar *>("text/xml"));
  xmlNewChild(dataObjFormat, xadesNs, reinterpret_cast<const xmlChar *>("Encoding"),
              reinterpret_cast<const xmlChar *>("UTF-8"));

  // Firmar: xmlsec1 calcula ambos Reference/DigestValue (sobre el documento
  // completo y sobre las SignedProperties ya construidas) y rellena
  // SignatureValue + KeyInfo.
  xmlSecDSigCtxPtr dsigCtx = xmlSecDSigCtxCreate(0);
  if (dsigCtx == 0) {
    xmlFreeDoc(doc);
    error = QString::fromLatin1("xmlSecDSigCtxCreate() ha fallado");
    return QString::null;
  }
  dsigCtx->signKey = xmlSecKeyDuplicate(static_cast<xmlSecKeyPtr>(key_));

  int rc = xmlSecDSigCtxSign(dsigCtx, signNode);
  bool ok = (rc >= 0 && dsigCtx->status == xmlSecDSigStatusSucceeded);
  if (!ok)
    error = QString::fromLatin1("La firma XAdES ha fallado (ver stderr para el detalle de xmlsec1)");

  xmlSecDSigCtxDestroy(dsigCtx);

  if (!ok) {
    xmlFreeDoc(doc);
    return QString::null;
  }

  xmlChar *out = 0;
  int outLen = 0;
  xmlDocDumpFormatMemoryEnc(doc, &out, &outLen, "UTF-8", 0);
  QString result = QString::fromUtf8(reinterpret_cast<const char *>(out), outLen);
  xmlFree(out);
  xmlFreeDoc(doc);

  return result;
}
